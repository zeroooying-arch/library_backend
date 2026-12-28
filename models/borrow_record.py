"""
borrow_records 借阅记录表模型（对应 C 的建表 SQL 2.5 节）。

说明：
- 每借出一本书产生一条记录；续借只更新原记录的 due_date / renew_count，不新建记录；
- status：borrowing 借阅中 / returned 已归还；return_date 为空表示尚未归还；
- 逾期不单独存状态：status = 'borrowing' 且 due_date < 今天 即为逾期，
  逾期天数 = 今天 - due_date（由业务层计算）。
- user / book 关系设为 lazy="joined"：查借阅记录时自动带出读者和图书信息
  （列表接口要展示 book_title、username、real_name）。
"""
from datetime import date, datetime
from typing import TYPE_CHECKING, Optional

from sqlalchemy import Date, DateTime, ForeignKey, String
from sqlalchemy.orm import Mapped, mapped_column, relationship

from database import Base
from models.types import BigIntUnsigned, IntUnsigned

if TYPE_CHECKING:
    from models.book import Book
    from models.user import User


class BorrowRecord(Base):
    __tablename__ = "borrow_records"

    borrow_id: Mapped[int] = mapped_column(BigIntUnsigned, primary_key=True, autoincrement=True)
    user_id: Mapped[int] = mapped_column(
        BigIntUnsigned, ForeignKey("users.user_id"), nullable=False, comment="借阅用户 ID"
    )
    book_id: Mapped[int] = mapped_column(
        BigIntUnsigned, ForeignKey("books.book_id"), nullable=False, comment="图书 ID"
    )
    borrow_date: Mapped[date] = mapped_column(Date, nullable=False, comment="借阅日期")
    due_date: Mapped[date] = mapped_column(Date, nullable=False, comment="应还日期")
    return_date: Mapped[Optional[date]] = mapped_column(Date, nullable=True, comment="实际归还日期")
    status: Mapped[str] = mapped_column(String(20), nullable=False, default="borrowing",
                                        comment="借阅状态：borrowing / returned")
    renew_count: Mapped[int] = mapped_column(IntUnsigned, nullable=False, default=0,
                                             comment="已续借次数")
    created_at: Mapped[datetime] = mapped_column(DateTime, nullable=False, default=datetime.now)
    updated_at: Mapped[datetime] = mapped_column(DateTime, nullable=False, default=datetime.now,
                                                 onupdate=datetime.now)

    # 多对一：借阅记录属于一个读者、一本图书（查记录时自动带出读者/图书信息）
    user: Mapped["User"] = relationship(lazy="joined")
    book: Mapped["Book"] = relationship(lazy="joined")
