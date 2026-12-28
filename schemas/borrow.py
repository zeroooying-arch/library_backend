"""借阅 / 归还 / 续借 / 逾期相关的请求与响应结构（接口文档 5.0 ~ 6.2）。"""
from typing import Optional

from pydantic import BaseModel, Field


class BorrowCreate(BaseModel):
    """POST /api/borrow-records 请求体（5.1）。"""

    book_id: int = Field(gt=0)


class BorrowRecordOut(BaseModel):
    """读者视角的借阅记录（5.0，用于 5.2 我的借阅记录）。"""

    borrow_id: int
    book_id: int
    book_title: str
    borrow_date: str
    due_date: str
    return_date: Optional[str] = None
    status: str
    renew_count: int
    overdue_days: int = 0


class BorrowRecordAdminOut(BorrowRecordOut):
    """管理员视角的借阅记录（5.0）：在读者视角基础上增加读者信息。"""

    user_id: int
    username: str
    real_name: str


class BorrowRecordPage(BaseModel):
    """5.2 查询我的借阅记录 分页结构。"""

    total: int
    page: int
    page_size: int
    items: list[BorrowRecordOut]


class BorrowRecordAdminPage(BaseModel):
    """5.3 管理员查询全部借阅记录 分页结构。"""

    total: int
    page: int
    page_size: int
    items: list[BorrowRecordAdminOut]


class BorrowResult(BaseModel):
    """5.1 借阅成功返回的 data。"""

    borrow_id: int
    book_id: int
    book_title: str
    borrow_date: str
    due_date: str
    status: str = "borrowing"
    renew_count: int = 0


class RenewResult(BaseModel):
    """5.5 续借成功返回的 data。"""

    borrow_id: int
    book_id: int
    book_title: str
    due_date: str
    renew_count: int


class OverdueItem(BaseModel):
    """6.1 查询我的逾期记录 列表项。"""

    borrow_id: int
    book_id: int
    book_title: str
    borrow_date: str
    due_date: str
    overdue_days: int


class OverdueAdminItem(BaseModel):
    """6.2 管理员查询所有逾期记录 列表项。"""

    borrow_id: int
    user_id: int
    username: str
    real_name: str
    book_id: int
    book_title: str
    borrow_date: str
    due_date: str
    overdue_days: int


class OverdueAdminPage(BaseModel):
    """6.2 管理员查询所有逾期记录 分页结构。"""

    total: int
    page: int
    page_size: int
    items: list[OverdueAdminItem]
