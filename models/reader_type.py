"""
reader_types 读者类型规则表模型。

初始化数据（由 C 的初始化 SQL 插入）：
本科生 5 本 / 30 天 / 续借 1 次；研究生 8 本 / 45 天 / 1 次；教师 10 本 / 60 天 / 1 次。
借阅规则一律从本表读取，不写死在代码里。
"""
from datetime import datetime
from typing import TYPE_CHECKING

from sqlalchemy import DateTime, String
from sqlalchemy.orm import Mapped, mapped_column, relationship

from database import Base
from models.types import BigIntUnsigned, IntUnsigned

if TYPE_CHECKING:
    from models.user import User


class ReaderType(Base):
    __tablename__ = "reader_types"

    reader_type_id: Mapped[int] = mapped_column(BigIntUnsigned, primary_key=True, autoincrement=True)
    type_code: Mapped[str] = mapped_column(String(30), unique=True, nullable=False,
                                           comment="类型代码：undergraduate / postgraduate / teacher")
    type_name: Mapped[str] = mapped_column(String(30), unique=True, nullable=False,
                                           comment="类型名称：本科生 / 研究生 / 教师")
    max_borrow_count: Mapped[int] = mapped_column(IntUnsigned, nullable=False, comment="最大可借数量")
    loan_days: Mapped[int] = mapped_column(IntUnsigned, nullable=False, comment="借阅期限（天）")
    max_renew_count: Mapped[int] = mapped_column(IntUnsigned, nullable=False, default=1,
                                                 comment="每本书最多续借次数")
    created_at: Mapped[datetime] = mapped_column(DateTime, nullable=False, default=datetime.now)

    # 一对多：一个读者类型对应多个读者
    readers: Mapped[list["User"]] = relationship(back_populates="reader_type")
