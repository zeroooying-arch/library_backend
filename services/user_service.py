"""
读者账户管理业务逻辑（C 负责，接口文档 7.1 ~ 7.6）。

已实现功能：
- user_to_out：User ORM → ReaderUserOut（schemas/user.py 的 11 个字段，不含 password_hash）
- list_readers：读者列表（关键词 / 读者类型 / 状态筛选 + 分页）
- get_reader：读者详情
- create_reader：添加读者（账号唯一、密码哈希、role 固定 reader、默认 active）
- update_reader：修改读者信息（姓名 / 电话 / 邮箱 / 读者类型，部分更新）
- update_reader_status：启用 / 禁用读者账户
- reset_reader_password：重置读者密码

内部辅助：_reader_type_by_id / _reader_type_by_code / _get_reader_or_404
"""
from sqlalchemy import func, or_, select
from sqlalchemy.exc import IntegrityError
from sqlalchemy.orm import Session
from fastapi import HTTPException

from models.reader_type import ReaderType
from models.user import User
from schemas.user import ReaderListPage, ReaderUserOut
from services.auth_service import hash_password


def _reader_type_by_id(db: Session, reader_type_id: int) -> ReaderType:
    reader_type = db.get(ReaderType, reader_type_id)
    if reader_type is None:
        raise HTTPException(status_code=400, detail="读者类型不存在")
    return reader_type


def _reader_type_by_code(db: Session, reader_type_code: str) -> ReaderType:
    reader_type = db.scalars(
        select(ReaderType).where(ReaderType.type_code == reader_type_code)
    ).first()
    if reader_type is None:
        raise HTTPException(status_code=400, detail="读者类型不存在")
    return reader_type


def _get_reader_or_404(db: Session, user_id: int) -> User:
    user = db.get(User, user_id)
    if user is None or user.role != "reader":
        raise HTTPException(status_code=404, detail="读者不存在")
    return user


def user_to_out(user: User) -> ReaderUserOut:
    """与登录接口的 UserOut 字段保持一致，绝不返回 password_hash。"""
    reader_type = user.reader_type
    return ReaderUserOut(
        user_id=user.user_id,
        username=user.username,
        real_name=user.real_name,
        role=user.role,
        reader_type_id=user.reader_type_id,
        reader_type_code=reader_type.type_code if reader_type else None,
        reader_type_name=reader_type.type_name if reader_type else None,
        phone=user.phone,
        email=user.email,
        status=user.status,
        created_at=user.created_at.strftime("%Y-%m-%d %H:%M:%S"),
    )


def list_readers(
    db: Session,
    keyword: str | None = None,
    reader_type_id: int | None = None,
    reader_type_code: str | None = None,
    status: str | None = None,
    page: int = 1,
    page_size: int = 10,
) -> ReaderListPage:
    if reader_type_id is not None and reader_type_code is not None:
        raise HTTPException(status_code=400, detail="reader_type_id 和 reader_type_code 只能选择一个")
    if status is not None and status not in ("active", "disabled"):
        raise HTTPException(status_code=400, detail="status 只能是 active 或 disabled")

    stmt = select(User).where(User.role == "reader")
    if keyword and keyword.strip():
        pattern = f"%{keyword.strip()}%"
        stmt = stmt.where(or_(User.username.ilike(pattern), User.real_name.ilike(pattern)))
    if reader_type_id is not None:
        stmt = stmt.where(User.reader_type_id == reader_type_id)
    if reader_type_code is not None:
        stmt = stmt.join(ReaderType).where(ReaderType.type_code == reader_type_code)
    if status is not None:
        stmt = stmt.where(User.status == status)

    count_stmt = select(func.count()).select_from(stmt.order_by(None).subquery())
    total = db.scalar(count_stmt) or 0
    users = db.scalars(
        stmt.order_by(User.user_id.asc()).offset((page - 1) * page_size).limit(page_size)
    ).unique().all()
    return ReaderListPage(
        total=total,
        page=page,
        page_size=page_size,
        items=[user_to_out(user) for user in users],
    )


def get_reader(db: Session, user_id: int) -> ReaderUserOut:
    return user_to_out(_get_reader_or_404(db, user_id))


def create_reader(db: Session, payload) -> ReaderUserOut:
    username = payload.username.strip()
    existing = db.scalars(select(User).where(User.username == username)).first()
    if existing is not None:
        raise HTTPException(status_code=400, detail="账号已存在")

    if payload.reader_type_id is not None:
        reader_type = _reader_type_by_id(db, payload.reader_type_id)
    else:
        reader_type = _reader_type_by_code(db, payload.reader_type_code)

    user = User(
        username=username,
        password_hash=hash_password(payload.password),
        real_name=payload.real_name.strip(),
        role="reader",
        reader_type_id=reader_type.reader_type_id,
        phone=payload.phone,
        email=payload.email,
        status="active",
    )
    db.add(user)
    try:
        db.commit()
        db.refresh(user)
    except IntegrityError:
        db.rollback()
        # 处理并发创建时唯一索引兜底
        raise HTTPException(status_code=400, detail="账号已存在")
    return user_to_out(user)


def update_reader(db: Session, user_id: int, payload) -> ReaderUserOut:
    user = _get_reader_or_404(db, user_id)
    fields = payload.model_fields_set

    if "real_name" in fields:
        user.real_name = payload.real_name.strip()
    if "phone" in fields:
        user.phone = payload.phone
    if "email" in fields:
        user.email = payload.email
    if "reader_type_id" in fields:
        user.reader_type_id = _reader_type_by_id(db, payload.reader_type_id).reader_type_id
    elif "reader_type_code" in fields:
        user.reader_type_id = _reader_type_by_code(db, payload.reader_type_code).reader_type_id

    db.commit()
    db.refresh(user)
    return user_to_out(user)


def update_reader_status(db: Session, user_id: int, status: str) -> ReaderUserOut:
    user = _get_reader_or_404(db, user_id)
    user.status = status
    db.commit()
    db.refresh(user)
    return user_to_out(user)


def reset_reader_password(db: Session, user_id: int, new_password: str) -> None:
    user = _get_reader_or_404(db, user_id)
    user.password_hash = hash_password(new_password)
    db.commit()
