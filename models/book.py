"""
books 图书信息表模型（对应 C 的建表 SQL 2.4 节）。

说明：
- 库存方式：一种书一条记录，total_stock 馆藏总册数 / available_stock 当前可借册数；
- 约束 0 <= available_stock <= total_stock 由业务层保证（数据库端另有 CHECK 约束）；
- status：active 上架可借 / off_shelf 已下架（软删除，历史借阅记录保留）；
- isbn 允许为空，填写时全局唯一。
"""
from datetime import date, datetime
from decimal import Decimal
from typing import TYPE_CHECKING, Optional

from sqlalchemy import Date, DateTime, ForeignKey, Numeric, String, Text
from sqlalchemy.orm import Mapped, mapped_column, relationship

from database import Base
from models.types import BigIntUnsigned, IntUnsigned

if TYPE_CHECKING:
    from models.category import Category


class Book(Base):
    __tablename__ = "books"

    book_id: Mapped[int] = mapped_column(BigIntUnsigned, primary_key=True, autoincrement=True)
    isbn: Mapped[Optional[str]] = mapped_column(String(20), unique=True, nullable=True,
                                                comment="ISBN 编号，可空且唯一")
    title: Mapped[str] = mapped_column(String(200), nullable=False, comment="图书名称")
    author: Mapped[str] = mapped_column(String(100), nullable=False, comment="作者")
    category_id: Mapped[int] = mapped_column(
        BigIntUnsigned, ForeignKey("categories.category_id"), nullable=False, comment="所属分类 ID"
    )
    publisher: Mapped[Optional[str]] = mapped_column(String(100), nullable=True, comment="出版社")
    publish_date: Mapped[Optional[date]] = mapped_column(Date, nullable=True, comment="出版日期")
    price: Mapped[Optional[Decimal]] = mapped_column(Numeric(10, 2), nullable=True, comment="图书价格")
    total_stock: Mapped[int] = mapped_column(IntUnsigned, nullable=False, default=0, comment="馆藏总册数")
    available_stock: Mapped[int] = mapped_column(IntUnsigned, nullable=False, default=0,
                                                 comment="当前可借册数")
    description: Mapped[Optional[str]] = mapped_column(Text, nullable=True, comment="图书简介")
    status: Mapped[str] = mapped_column(String(20), nullable=False, default="active",
                                        comment="图书状态：active / off_shelf")
    created_at: Mapped[datetime] = mapped_column(DateTime, nullable=False, default=datetime.now)
    updated_at: Mapped[datetime] = mapped_column(DateTime, nullable=False, default=datetime.now,
                                                 onupdate=datetime.now)

    # 多对一：一本图书属于一个分类（lazy="joined"：查图书时自动带出分类）
    category: Mapped["Category"] = relationship(back_populates="books", lazy="joined")
