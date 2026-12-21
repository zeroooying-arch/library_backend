"""
认证模块的请求 / 响应数据结构（对照 API 接口文档 2.1 ~ 2.3）。
"""
from typing import Optional

from pydantic import BaseModel, Field


class LoginRequest(BaseModel):
    """POST /api/auth/login 请求体。"""

    username: str = Field(min_length=1, max_length=50)
    password: str = Field(min_length=1, max_length=72)


class UserOut(BaseModel):
    """用户输出对象（文档 7.0），永不含 password_hash。"""

    user_id: int
    username: str
    real_name: str
    role: str
    reader_type_id: Optional[int] = None
    reader_type_code: Optional[str] = None
    reader_type_name: Optional[str] = None
    phone: Optional[str] = None
    email: Optional[str] = None
    status: str
    created_at: str


class ChangePasswordRequest(BaseModel):
    """PUT /api/auth/password 请求体。"""

    old_password: str = Field(min_length=1, max_length=72)
    new_password: str = Field(min_length=6, max_length=32)
