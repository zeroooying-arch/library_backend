"""
借阅 / 归还 / 续借 / 逾期业务逻辑（接口文档第五、六章）。

已实现功能：
- borrow_book：借阅图书（7 项校验；借阅记录 + 库存减 1 同一事务，防并发超借）
- list_my_borrows：查询我的借阅记录（status 筛选 + 分页，borrow_date/borrow_id 降序）
- list_all_borrows：管理员查询全部借阅记录（读者/图书/状态/关键词筛选 + 分页）
- return_book：管理员归还确认（记录更新 + 库存加 1 同一事务，防重复归还）
- renew_book：续借（本人 / 未归还 / 未逾期 / 次数上限校验，due_date 按原应还日期顺延 loan_days）
- list_my_overdue：查询我的逾期记录（不分页，due_date 升序）
- list_all_overdue：管理员查询所有逾期记录（关键词筛选 + 分页，逾期天数降序）
- record_to_out / record_to_admin_out：BorrowRecord ORM → 读者 / 管理员视角输出对象

逾期统一口径：status = 'borrowing' 且 due_date < 今天；逾期天数 = 今天 - due_date
（应还日期当天不算逾期）。逾期不落库，全部实时计算。
"""
from datetime import date, timedelta
from typing import Optional

from fastapi import HTTPException
from sqlalchemy import func, or_, select, update
from sqlalchemy.orm import Session

from models.book import Book
from models.borrow_record import BorrowRecord
from models.user import User
from schemas.borrow import (
    BorrowCreate,
    BorrowRecordAdminOut,
    BorrowRecordAdminPage,
    BorrowRecordOut,
    BorrowRecordPage,
    BorrowResult,
    OverdueAdminItem,
    OverdueAdminPage,
    OverdueItem,
    RenewResult,
)


# ---------------------------------------------------------------- 公共辅助

def _overdue_days(record: BorrowRecord, today: date) -> int:
    """未归还且过了应还日期才算逾期（应还日期当天不算逾期）。"""
    if record.status == "borrowing" and record.due_date < today:
        return (today - record.due_date).days
    return 0


def record_to_out(record: BorrowRecord, today: Optional[date] = None) -> BorrowRecordOut:
    """读者视角的借阅记录输出（5.0）。"""
    today = today or date.today()
    return BorrowRecordOut(
        borrow_id=record.borrow_id,
        book_id=record.book_id,
        book_title=record.book.title,
        borrow_date=record.borrow_date.isoformat(),
        due_date=record.due_date.isoformat(),
        return_date=record.return_date.isoformat() if record.return_date else None,
        status=record.status,
        renew_count=record.renew_count,
        overdue_days=_overdue_days(record, today),
    )


def record_to_admin_out(record: BorrowRecord, today: Optional[date] = None) -> BorrowRecordAdminOut:
    """管理员视角的借阅记录输出：在读者视角基础上多 user_id / username / real_name。"""
    base = record_to_out(record, today)
    return BorrowRecordAdminOut(
        **base.model_dump(),
        user_id=record.user_id,
        username=record.user.username,
        real_name=record.user.real_name,
    )


def _get_borrow_or_404(db: Session, borrow_id: int, for_update: bool = False) -> BorrowRecord:
    stmt = select(BorrowRecord).where(BorrowRecord.borrow_id == borrow_id)
    if for_update:
        stmt = stmt.with_for_update()
    record = db.scalars(stmt).first()
    if record is None:
        raise HTTPException(status_code=404, detail="借阅记录不存在")
    return record


def _check_status_filter(status: Optional[str]) -> None:
    if status is not None and status not in ("borrowing", "returned"):
        raise HTTPException(status_code=400, detail="status 只能是 borrowing 或 returned")


# ---------------------------------------------------------------- 5.1 借阅图书

def borrow_book(db: Session, user: User, payload: BorrowCreate) -> BorrowResult:
    """借阅图书：按文档 5.1 的检查顺序校验，全部通过后同一事务写记录 + 库存减 1。"""
    # 1. 当前账号是否正常（get_current_user 已拦截停用账号，这里按文档再兜底一次）
    if user.status != "active":
        raise HTTPException(status_code=403, detail="账号已被停用，无法借阅")
    if user.role != "reader":
        raise HTTPException(status_code=403, detail="当前用户没有操作权限")

    # 2/3. 图书是否存在、是否上架（对图书行加锁，防止并发超借）
    book = db.scalars(
        select(Book).where(Book.book_id == payload.book_id).with_for_update()
    ).first()
    if book is None:
        raise HTTPException(status_code=404, detail="图书不存在")
    if book.status != "active":
        raise HTTPException(status_code=400, detail="图书已下架，无法借阅")

    # 4. 同一读者同一本书只能有一条未归还记录
    same_unreturned = db.scalars(
        select(BorrowRecord).where(
            BorrowRecord.user_id == user.user_id,
            BorrowRecord.book_id == book.book_id,
            BorrowRecord.status == "borrowing",
        )
    ).first()
    if same_unreturned is not None:
        raise HTTPException(status_code=400, detail="您已借阅该书且尚未归还")

    # 5. 可借库存是否 > 0
    if book.available_stock <= 0:
        raise HTTPException(status_code=400, detail="可借库存不足")

    today = date.today()

    # 6. 当前在借数量是否达到读者类型上限
    reader_type = user.reader_type
    if reader_type is None:
        raise HTTPException(status_code=400, detail="读者类型未配置，请联系管理员")
    borrowing_count = db.scalar(
        select(func.count()).select_from(BorrowRecord).where(
            BorrowRecord.user_id == user.user_id,
            BorrowRecord.status == "borrowing",
        )
    ) or 0
    if borrowing_count >= reader_type.max_borrow_count:
        raise HTTPException(
            status_code=400, detail=f"已达到最大借阅数量（{reader_type.max_borrow_count} 本）"
        )

    # 7. 是否存在逾期未还图书
    overdue_count = db.scalar(
        select(func.count()).select_from(BorrowRecord).where(
            BorrowRecord.user_id == user.user_id,
            BorrowRecord.status == "borrowing",
            BorrowRecord.due_date < today,
        )
    ) or 0
    if overdue_count > 0:
        raise HTTPException(status_code=400, detail="存在逾期未还图书，请先归还后再借阅")

    # 全部通过：创建借阅记录 + 库存减 1（同一事务）
    borrow_date = today
    due_date = borrow_date + timedelta(days=reader_type.loan_days)
    book_title = book.title

    record = BorrowRecord(
        user_id=user.user_id,
        book_id=book.book_id,
        borrow_date=borrow_date,
        due_date=due_date,
        return_date=None,
        status="borrowing",
        renew_count=0,
    )
    db.add(record)
    # 带 available_stock > 0 条件的原子更新：并发下库存被抢光时 rowcount 为 0，整体回滚
    result = db.execute(
        update(Book)
        .where(Book.book_id == book.book_id, Book.available_stock > 0)
        .values(available_stock=Book.available_stock - 1)
    )
    if result.rowcount != 1:
        db.rollback()
        raise HTTPException(status_code=400, detail="可借库存不足")
    try:
        db.commit()
    except Exception:
        db.rollback()
        raise
    db.refresh(record)
    return BorrowResult(
        borrow_id=record.borrow_id,
        book_id=record.book_id,
        book_title=book_title,
        borrow_date=borrow_date.isoformat(),
        due_date=due_date.isoformat(),
        status="borrowing",
        renew_count=0,
    )


# ---------------------------------------------------------------- 5.2 / 5.3 查询借阅记录

def list_my_borrows(
    db: Session,
    user: User,
    status: Optional[str] = None,
    page: int = 1,
    page_size: int = 10,
) -> BorrowRecordPage:
    """查询当前登录读者的借阅记录（不传 status 为全部；borrow_date、borrow_id 降序）。"""
    _check_status_filter(status)

    stmt = select(BorrowRecord).where(BorrowRecord.user_id == user.user_id)
    if status is not None:
        stmt = stmt.where(BorrowRecord.status == status)

    total = db.scalar(select(func.count()).select_from(stmt.order_by(None).subquery())) or 0
    records = db.scalars(
        stmt.order_by(BorrowRecord.borrow_date.desc(), BorrowRecord.borrow_id.desc())
        .offset((page - 1) * page_size)
        .limit(page_size)
    ).all()
    today = date.today()
    return BorrowRecordPage(
        total=total,
        page=page,
        page_size=page_size,
        items=[record_to_out(record, today) for record in records],
    )


def list_all_borrows(
    db: Session,
    reader_id: Optional[int] = None,
    book_id: Optional[int] = None,
    status: Optional[str] = None,
    keyword: Optional[str] = None,
    page: int = 1,
    page_size: int = 10,
) -> BorrowRecordAdminPage:
    """管理员查询全部借阅记录（读者/图书/状态/关键词筛选 + 分页）。"""
    _check_status_filter(status)

    stmt = (
        select(BorrowRecord)
        .join(User, BorrowRecord.user_id == User.user_id)
        .join(Book, BorrowRecord.book_id == Book.book_id)
    )
    if reader_id is not None:
        stmt = stmt.where(BorrowRecord.user_id == reader_id)
    if book_id is not None:
        stmt = stmt.where(BorrowRecord.book_id == book_id)
    if status is not None:
        stmt = stmt.where(BorrowRecord.status == status)
    if keyword and keyword.strip():
        pattern = f"%{keyword.strip()}%"
        stmt = stmt.where(or_(
            User.username.ilike(pattern),
            User.real_name.ilike(pattern),
            Book.title.ilike(pattern),
        ))

    total = db.scalar(select(func.count()).select_from(stmt.order_by(None).subquery())) or 0
    records = db.scalars(
        stmt.order_by(BorrowRecord.borrow_date.desc(), BorrowRecord.borrow_id.desc())
        .offset((page - 1) * page_size)
        .limit(page_size)
    ).all()
    today = date.today()
    return BorrowRecordAdminPage(
        total=total,
        page=page,
        page_size=page_size,
        items=[record_to_admin_out(record, today) for record in records],
    )


# ---------------------------------------------------------------- 5.4 归还确认

def return_book(db: Session, borrow_id: int) -> BorrowRecordAdminOut:
    """管理员确认归还：借阅记录更新与库存回补在同一个事务中完成。"""
    record = _get_borrow_or_404(db, borrow_id, for_update=True)
    if record.status == "returned":
        raise HTTPException(status_code=400, detail="该借阅记录已归还，不能重复归还")

    # 对图书行加锁后再回补库存（已下架图书也照常回补，但保持下架状态）
    book = db.scalars(
        select(Book).where(Book.book_id == record.book_id).with_for_update()
    ).first()

    record.return_date = date.today()
    record.status = "returned"

    if book is not None:
        # 带 available_stock < total_stock 条件，保证可借库存不超过总库存
        result = db.execute(
            update(Book)
            .where(Book.book_id == book.book_id, Book.available_stock < Book.total_stock)
            .values(available_stock=Book.available_stock + 1)
        )
        if result.rowcount != 1:
            db.rollback()
            raise HTTPException(status_code=500, detail="库存数据异常，归还失败")

    try:
        db.commit()
    except Exception:
        db.rollback()
        raise
    db.refresh(record)
    # 二期扩展点：归还成功后若有有效预约队列，触发队首预约提醒（当前无预约表，跳过）
    return record_to_admin_out(record)


# ---------------------------------------------------------------- 5.5 续借

def renew_book(db: Session, user: User, borrow_id: int) -> RenewResult:
    """读者本人续借：due_date 在原应还日期基础上顺延该读者类型的 loan_days。"""
    # 1. 借阅记录是否存在
    record = _get_borrow_or_404(db, borrow_id, for_update=True)

    # 2. 是否本人记录（管理员调用也会在这里被 403 拦截）
    if record.user_id != user.user_id:
        raise HTTPException(status_code=403, detail="只能续借自己的借阅记录")

    # 3. 是否尚未归还
    if record.status != "borrowing":
        raise HTTPException(status_code=400, detail="该借阅记录已归还，无法续借")

    today = date.today()

    # 4. 是否已逾期（应还日期当天不算逾期，仍可续借）
    if record.due_date < today:
        raise HTTPException(status_code=400, detail="图书已逾期，无法续借")

    # 5. 续借次数是否达到上限
    reader_type = user.reader_type
    if reader_type is None:
        raise HTTPException(status_code=400, detail="读者类型未配置，请联系管理员")
    if record.renew_count >= reader_type.max_renew_count:
        raise HTTPException(status_code=400, detail="已达到最多续借次数")

    # 6. 该书是否存在其他读者的有效预约 —— 二期检查，当前无预约表跳过

    record.due_date = record.due_date + timedelta(days=reader_type.loan_days)
    record.renew_count = record.renew_count + 1
    try:
        db.commit()
    except Exception:
        db.rollback()
        raise
    db.refresh(record)
    return RenewResult(
        borrow_id=record.borrow_id,
        book_id=record.book_id,
        book_title=record.book.title,
        due_date=record.due_date.isoformat(),
        renew_count=record.renew_count,
    )


# ---------------------------------------------------------------- 6.1 / 6.2 逾期查询

def list_my_overdue(db: Session, user: User) -> list[OverdueItem]:
    """当前登录读者所有未归还的逾期记录（不分页，due_date 升序）。"""
    today = date.today()
    records = db.scalars(
        select(BorrowRecord)
        .where(
            BorrowRecord.user_id == user.user_id,
            BorrowRecord.status == "borrowing",
            BorrowRecord.due_date < today,
        )
        .order_by(BorrowRecord.due_date.asc(), BorrowRecord.borrow_id.asc())
    ).all()
    return [
        OverdueItem(
            borrow_id=record.borrow_id,
            book_id=record.book_id,
            book_title=record.book.title,
            borrow_date=record.borrow_date.isoformat(),
            due_date=record.due_date.isoformat(),
            overdue_days=(today - record.due_date).days,
        )
        for record in records
    ]


def list_all_overdue(
    db: Session,
    keyword: Optional[str] = None,
    page: int = 1,
    page_size: int = 10,
) -> OverdueAdminPage:
    """管理员查询所有逾期记录（关键词匹配读者姓名/账号/书名；逾期天数降序 = due_date 升序）。"""
    today = date.today()
    stmt = (
        select(BorrowRecord)
        .join(User, BorrowRecord.user_id == User.user_id)
        .join(Book, BorrowRecord.book_id == Book.book_id)
        .where(
            BorrowRecord.status == "borrowing",
            BorrowRecord.due_date < today,
        )
    )
    if keyword and keyword.strip():
        pattern = f"%{keyword.strip()}%"
        stmt = stmt.where(or_(
            User.username.ilike(pattern),
            User.real_name.ilike(pattern),
            Book.title.ilike(pattern),
        ))

    total = db.scalar(select(func.count()).select_from(stmt.order_by(None).subquery())) or 0
    records = db.scalars(
        stmt.order_by(BorrowRecord.due_date.asc(), BorrowRecord.borrow_id.asc())
        .offset((page - 1) * page_size)
        .limit(page_size)
    ).all()
    items = [
        OverdueAdminItem(
            borrow_id=record.borrow_id,
            user_id=record.user_id,
            username=record.user.username,
            real_name=record.user.real_name,
            book_id=record.book_id,
            book_title=record.book.title,
            borrow_date=record.borrow_date.isoformat(),
            due_date=record.due_date.isoformat(),
            overdue_days=(today - record.due_date).days,
        )
        for record in records
    ]
    return OverdueAdminPage(total=total, page=page, page_size=page_size, items=items)
