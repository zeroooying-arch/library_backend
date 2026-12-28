"""读者类型规则输出结构（接口文档 2.4）。"""
from pydantic import BaseModel


class ReaderTypeOut(BaseModel):
    """GET /api/reader-types 列表里的单个元素（借阅规则来自 reader_types 表）。"""

    reader_type_id: int
    type_code: str
    type_name: str
    max_borrow_count: int
    loan_days: int
    max_renew_count: int
