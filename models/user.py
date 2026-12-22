"""
users 用户信息表模型（管理员与普通读者共用）。

说明（对齐 C 的数据库结构）：
- role 区分管理员（admin）和普通读者（reader）。
- 普通读者通过 reader_type_id 关联 reader_types 表；管理员该字段为 NULL。
- 停用账号（status = 'disabled'）不能登录、不能借阅。
- 密码只存 bcrypt 哈希（password_hash），接口任何地方都不返回它。
"""
from datetime import datetime
from typing import TYPE_CHECKING, Optional

from sqlalchemy import DateTime, ForeignKey, String
from sqlalchemy.orm import Mapped, mapped_column, relationship

from database import Base
from models.types import BigIntUnsigned

if TYPE_CHECKING:
    from models.reader_type import ReaderType


class User(Base):
    __tablename__ = "users"

    user_id: Mapped[int] = mapped_column(BigIntUnsigned, primary_key=True, autoincrement=True)
    username: Mapped[str] = mapped_column(String(50), unique=True, nullable=False, index=True,
                                          comment="登录账号")
    password_hash: Mapped[str] = mapped_column(String(255), nullable=False, comment="bcrypt 密码哈希")
    real_name: Mapped[str] = mapped_column(String(50), nullable=False, comment="真实姓名")
    role: Mapped[str] = mapped_column(String(20), nullable=False, default="reader",
                                      comment="用户角色：admin / reader")
    reader_type_id: Mapped[Optional[int]] = mapped_column(
        BigIntUnsigned, ForeignKey("reader_types.reader_type_id"), nullable=True,
        comment="读者类型 ID，管理员为空",
    )
    phone: Mapped[Optional[str]] = mapped_column(String(20), nullable=True, comment="联系电话")
    email: Mapped[Optional[str]] = mapped_column(String(100), nullable=True, comment="邮箱")
    status: Mapped[str] = mapped_column(String(20), nullable=False, default="active",
                                        comment="账号状态：active / disabled")
    created_at: Mapped[datetime] = mapped_column(DateTime, nullable=False, default=datetime.now)
    updated_at: Mapped[datetime] = mapped_column(DateTime, nullable=False, default=datetime.now,
                                                 onupdate=datetime.now)

    # 多对一：普通读者属于一种读者类型（管理员为 None）
    # lazy="joined"：查用户时自动带出读者类型，省得返回用户信息时再查一次
    reader_type: Mapped[Optional["ReaderType"]] = relationship(back_populates="readers", lazy="joined")
