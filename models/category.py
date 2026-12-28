"""
categories 图书分类表模型（对应 C 的建表 SQL 2.3 节）。

一个分类可以对应多本图书；分类下仍有图书时不能删除该分类。
"""
from datetime import datetime
from typing import TYPE_CHECKING, Optional

from sqlalchemy import DateTime, String
from sqlalchemy.orm import Mapped, mapped_column, relationship

from database import Base
from models.types import BigIntUnsigned

if TYPE_CHECKING:
    from models.book import Book


class Category(Base):
    __tablename__ = "categories"

    category_id: Mapped[int] = mapped_column(BigIntUnsigned, primary_key=True, autoincrement=True)
    category_name: Mapped[str] = mapped_column(String(50), unique=True, nullable=False,
                                               comment="分类名称")
    description: Mapped[Optional[str]] = mapped_column(String(255), nullable=True, comment="分类描述")
    created_at: Mapped[datetime] = mapped_column(DateTime, nullable=False, default=datetime.now)

    # 一对多：一个分类下有多本图书
    books: Mapped[list["Book"]] = relationship(back_populates="category")
