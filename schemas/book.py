"""图书请求 / 响应结构（接口文档 4.0 ~ 4.5）。"""
from datetime import date
from typing import Literal, Optional

from pydantic import BaseModel, Field


class BookCreate(BaseModel):
    """POST /api/books 请求体（isbn 可空；填写时全局唯一）。"""

    isbn: Optional[str] = Field(default=None, max_length=20)
    title: str = Field(min_length=1, max_length=200)
    author: str = Field(min_length=1, max_length=100)
    category_id: int
    publisher: Optional[str] = Field(default=None, max_length=100)
    publish_date: Optional[date] = None
    price: Optional[float] = Field(default=None, ge=0, le=99999999.99)
    total_stock: int = Field(ge=0)
    description: Optional[str] = None


class BookUpdate(BaseModel):
    """PUT /api/books/{book_id} 请求体（只传要修改的字段）。

    注意：不接受 available_stock —— 可借库存只能由"总库存 - 已借出数量"推导。
    """

    isbn: Optional[str] = Field(default=None, max_length=20)
    title: Optional[str] = Field(default=None, min_length=1, max_length=200)
    author: Optional[str] = Field(default=None, min_length=1, max_length=100)
    category_id: Optional[int] = None
    publisher: Optional[str] = Field(default=None, max_length=100)
    publish_date: Optional[date] = None
    price: Optional[float] = Field(default=None, ge=0, le=99999999.99)
    total_stock: Optional[int] = Field(default=None, ge=0)
    description: Optional[str] = None
    status: Optional[Literal["active", "off_shelf"]] = None


class BookListItem(BaseModel):
    """图书列表项（4.1）——不含 description / created_at / updated_at。"""

    book_id: int
    isbn: Optional[str] = None
    title: str
    author: str
    publisher: Optional[str] = None
    publish_date: Optional[date] = None
    category_id: int
    category_name: Optional[str] = None
    price: Optional[float] = None
    total_stock: int
    available_stock: int
    status: str


class BookDetailOut(BookListItem):
    """图书详情（4.2）：在列表字段基础上多 description / created_at / updated_at。"""

    description: Optional[str] = None
    created_at: Optional[str] = None
    updated_at: Optional[str] = None


class BookListPage(BaseModel):
    """分页结构（4.1 的 data）。"""

    total: int
    page: int
    page_size: int
    items: list[BookListItem]
