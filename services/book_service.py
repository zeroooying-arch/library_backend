"""
图书管理业务逻辑（接口文档 4.1 ~ 4.5）。

已实现功能：
- book_to_list_item / book_to_detail：Book ORM → 列表项 / 详情输出对象
- list_books：图书列表（关键词/分类/状态筛选 + 分页；读者只能看到上架图书）
- get_book：图书详情（读者查询已下架图书按 404 处理，管理员可见）
- create_book：添加图书（分类必须存在、ISBN 填写时唯一、available_stock = total_stock）
- update_book：修改图书（部分更新；库存按"总库存 - 已借出数量"重算可借库存）
- delete_book：下架图书（软删除 status=off_shelf，历史借阅记录保留）

规则（已确认）：
- 图书不存在 → 404 "图书不存在"；已下架再下架 → 400 "图书已处于下架状态"；
- 修改库存时新 total_stock 不能小于已借出数量（原 total - 原 available）→ 400；
- 接口不允许直接改 available_stock，只能由总库存和借出数量推导。
"""
from typing import Optional

from fastapi import HTTPException
from sqlalchemy import func, or_, select
from sqlalchemy.exc import IntegrityError
from sqlalchemy.orm import Session

from models.book import Book
from models.category import Category
from schemas.book import BookCreate, BookDetailOut, BookListItem, BookListPage, BookUpdate


# ---------------------------------------------------------------- ORM → 输出对象

def book_to_list_item(book: Book) -> BookListItem:
    """图书列表项（不含 description / created_at / updated_at）。"""
    return BookListItem(
        book_id=book.book_id,
        isbn=book.isbn,
        title=book.title,
        author=book.author,
        publisher=book.publisher,
        publish_date=book.publish_date,
        category_id=book.category_id,
        category_name=book.category.category_name if book.category else None,
        price=book.price,
        total_stock=book.total_stock,
        available_stock=book.available_stock,
        status=book.status,
    )


def book_to_detail(book: Book) -> BookDetailOut:
    """图书详情（比列表项多 description / created_at / updated_at）。"""
    return BookDetailOut(
        **book_to_list_item(book).model_dump(),
        description=book.description,
        created_at=book.created_at.strftime("%Y-%m-%d %H:%M:%S") if book.created_at else None,
        updated_at=book.updated_at.strftime("%Y-%m-%d %H:%M:%S") if book.updated_at else None,
    )


# ---------------------------------------------------------------- 内部校验

def _get_book_or_404(db: Session, book_id: int) -> Book:
    book = db.get(Book, book_id)
    if book is None:
        raise HTTPException(status_code=404, detail="图书不存在")
    return book


def _check_category_exists(db: Session, category_id: int) -> None:
    if db.get(Category, category_id) is None:
        raise HTTPException(status_code=400, detail="分类不存在")


def _check_isbn_available(db: Session, isbn: str, exclude_id: Optional[int] = None) -> None:
    """ISBN 填写时全局唯一（修改时排除自己）。"""
    stmt = select(Book).where(Book.isbn == isbn)
    if exclude_id is not None:
        stmt = stmt.where(Book.book_id != exclude_id)
    if db.scalars(stmt).first() is not None:
        raise HTTPException(status_code=400, detail="ISBN 已存在")


def _clean_isbn(value: Optional[str]) -> Optional[str]:
    """ISBN 去首尾空格；空字符串按"未填写"处理（存 NULL，避免多个空串互相冲突）。"""
    return (value or "").strip() or None


# ---------------------------------------------------------------- 查询

def list_books(
    db: Session,
    keyword: Optional[str] = None,
    category_id: Optional[int] = None,
    status: Optional[str] = None,
    page: int = 1,
    page_size: int = 10,
    is_admin: bool = False,
) -> BookListPage:
    """图书列表。

    - keyword：模糊匹配 书名 / 作者 / ISBN / 出版社；
    - 读者（is_admin=False）：无论是否传 status，都只能看到 status='active' 的上架图书；
    - 管理员：可按 status 筛选（active / off_shelf），不传为全部；
    - 默认按 book_id 升序。
    """
    if is_admin and status is not None and status not in ("active", "off_shelf"):
        raise HTTPException(status_code=400, detail="status 只能是 active 或 off_shelf")

    stmt = select(Book)
    if not is_admin:
        stmt = stmt.where(Book.status == "active")
    elif status is not None:
        stmt = stmt.where(Book.status == status)

    if keyword and keyword.strip():
        pattern = f"%{keyword.strip()}%"
        stmt = stmt.where(or_(
            Book.title.ilike(pattern),
            Book.author.ilike(pattern),
            Book.isbn.ilike(pattern),
            Book.publisher.ilike(pattern),
        ))
    if category_id is not None:
        stmt = stmt.where(Book.category_id == category_id)

    total = db.scalar(select(func.count()).select_from(stmt.order_by(None).subquery())) or 0
    books = db.scalars(
        stmt.order_by(Book.book_id.asc()).offset((page - 1) * page_size).limit(page_size)
    ).all()
    return BookListPage(
        total=total,
        page=page,
        page_size=page_size,
        items=[book_to_list_item(book) for book in books],
    )


def get_book(db: Session, book_id: int, is_admin: bool = False) -> BookDetailOut:
    """图书详情：读者查询已下架图书按 404 处理（对读者不可见），管理员可正常查看。"""
    book = db.get(Book, book_id)
    if book is None or (not is_admin and book.status != "active"):
        raise HTTPException(status_code=404, detail="图书不存在")
    return book_to_detail(book)


# ---------------------------------------------------------------- 新增 / 修改 / 下架

def create_book(db: Session, payload: BookCreate) -> BookDetailOut:
    """添加图书：可借库存初始值等于总库存，状态默认 active。"""
    title = payload.title.strip()
    if not title:
        raise HTTPException(status_code=400, detail="书名不能为空")
    author = payload.author.strip()
    if not author:
        raise HTTPException(status_code=400, detail="作者不能为空")
    _check_category_exists(db, payload.category_id)

    isbn = _clean_isbn(payload.isbn)
    if isbn is not None:
        _check_isbn_available(db, isbn)

    book = Book(
        isbn=isbn,
        title=title,
        author=author,
        category_id=payload.category_id,
        publisher=payload.publisher,
        publish_date=payload.publish_date,
        price=payload.price,
        total_stock=payload.total_stock,
        available_stock=payload.total_stock,  # 新增时可借库存 = 总库存
        description=payload.description,
        status="active",
    )
    db.add(book)
    try:
        db.commit()
        db.refresh(book)
    except IntegrityError:
        # 并发添加相同 ISBN 时由数据库唯一索引兜底
        db.rollback()
        raise HTTPException(status_code=400, detail="ISBN 已存在")
    return book_to_detail(book)


def update_book(db: Session, book_id: int, payload: BookUpdate) -> BookDetailOut:
    """修改图书（部分更新：只处理请求里实际出现的字段）。

    库存规则：已借出数量 = 原 total_stock - 原 available_stock；
    新 total_stock 必须 >= 已借出数量，修改后 available_stock = 新 total_stock - 已借出数量。
    """
    book = _get_book_or_404(db, book_id)
    fields = payload.model_fields_set

    if "title" in fields and payload.title is not None:
        title = payload.title.strip()
        if not title:
            raise HTTPException(status_code=400, detail="书名不能为空")
        book.title = title

    if "author" in fields and payload.author is not None:
        author = payload.author.strip()
        if not author:
            raise HTTPException(status_code=400, detail="作者不能为空")
        book.author = author

    if "category_id" in fields and payload.category_id is not None:
        _check_category_exists(db, payload.category_id)
        book.category_id = payload.category_id

    if "isbn" in fields:
        # 显式传 null 或空字符串表示清空 ISBN
        isbn = _clean_isbn(payload.isbn)
        if isbn is not None:
            _check_isbn_available(db, isbn, exclude_id=book_id)
        book.isbn = isbn

    if "publisher" in fields:
        book.publisher = payload.publisher
    if "publish_date" in fields:
        book.publish_date = payload.publish_date
    if "price" in fields:
        book.price = payload.price
    if "description" in fields:
        book.description = payload.description
    if "status" in fields and payload.status is not None:
        book.status = payload.status

    if "total_stock" in fields and payload.total_stock is not None:
        borrowed = book.total_stock - book.available_stock
        if payload.total_stock < borrowed:
            raise HTTPException(
                status_code=400, detail=f"总库存不能小于已借出数量（{borrowed} 本）"
            )
        book.total_stock = payload.total_stock
        book.available_stock = payload.total_stock - borrowed

    try:
        db.commit()
    except IntegrityError:
        db.rollback()
        raise HTTPException(status_code=400, detail="ISBN 已存在")
    db.refresh(book)
    return book_to_detail(book)


def delete_book(db: Session, book_id: int) -> None:
    """下架图书（软删除）：status 置为 off_shelf，不物理删除，历史借阅记录保留。

    存在未归还借阅记录的图书也可以下架（不影响已借出图书的归还/续借），
    重新上架通过 update_book 传 status='active' 实现。
    """
    book = _get_book_or_404(db, book_id)
    if book.status == "off_shelf":
        raise HTTPException(status_code=400, detail="图书已处于下架状态")
    book.status = "off_shelf"
    db.commit()
