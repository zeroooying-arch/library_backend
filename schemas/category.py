"""图书分类的请求与响应结构（对应接口文档 3.1 ~ 3.4）。"""
from typing import Optional

from pydantic import BaseModel, Field


class CategoryCreate(BaseModel):
    """POST /api/categories 请求体。"""

    category_name: str = Field(min_length=1, max_length=50)
    description: Optional[str] = Field(default=None, max_length=255)


class CategoryUpdate(BaseModel):
    """PUT /api/categories/{category_id} 请求体（只传要修改的字段）。"""

    category_name: Optional[str] = Field(default=None, min_length=1, max_length=50)
    description: Optional[str] = Field(default=None, max_length=255)


class CategoryOut(BaseModel):
    """分类输出对象（GET /api/categories 列表里的单个元素）。"""

    category_id: int
    category_name: str
    description: Optional[str] = None
    created_at: Optional[str] = None
