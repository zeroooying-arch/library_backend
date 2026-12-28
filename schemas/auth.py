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
    """用户输出对象（文档 7.0），永不含 password_hash。

    created_at 声明为 Optional[str]：SQLAlchemy 模型里是 NOT NULL，
    但 C 的字段说明只写了"默认当前时间"、未明确 NOT NULL，且正式的建表 SQL 不在本仓库，
    所以保守按可空处理（转换函数在值为空时返回 None，与现有接口行为一致）。
    """

    user_id: int
    username: str
    real_name: str
    role: str
    reader_type_id: Optional[int] = None
    reader_type_code: Optional[str] = None
    reader_type_name: Optional[str] = None
    # 该读者类型的借阅规则（来自 reader_types 表；管理员没有读者类型，均为 None）
    max_borrow_count: Optional[int] = None
    loan_days: Optional[int] = None
    max_renew_count: Optional[int] = None
    phone: Optional[str] = None
    email: Optional[str] = None
    status: str
    created_at: Optional[str] = None


class LoginData(BaseModel):
    """POST /api/auth/login 成功时 data 的结构（接口文档 2.1）。

    字段名 token 与接口文档 V2.1、现有返回值和 Qt 端约定保持一致，
    不要改成 access_token。
    """

    token: str
    token_type: str
    expires_in: int
    user: UserOut


class ChangePasswordRequest(BaseModel):
    """PUT /api/auth/password 请求体。"""

    old_password: str = Field(min_length=1, max_length=72)
    new_password: str = Field(min_length=6, max_length=32)
