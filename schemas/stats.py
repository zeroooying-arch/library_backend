"""统计模块的响应数据结构（供接口文档与开发时类型参考）。"""
from pydantic import BaseModel


class StatisticsOverview(BaseModel):
    book_count: int
    total_stock: int
    available_stock: int
    current_borrows: int
    reader_count: int
    overdue_count: int


class BorrowTrendItem(BaseModel):
    date: str
    borrow_count: int
    return_count: int


class CategoryStatisticsItem(BaseModel):
    category_id: int
    category_name: str
    book_count: int
    total_stock: int


class PopularBookItem(BaseModel):
    book_id: int
    title: str
    author: str
    category_name: str | None
    borrow_count: int
