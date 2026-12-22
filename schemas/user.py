"""读者账户管理接口的请求与响应结构。"""
from typing import Optional, Literal

from pydantic import BaseModel, ConfigDict, Field, model_validator


class UserOut(BaseModel):
    """统一用户输出；严禁包含 password_hash。"""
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


class ReaderCreate(BaseModel):
    """POST /api/users/readers"""
    model_config = ConfigDict(extra="forbid")

    username: str = Field(min_length=1, max_length=50)
    password: str = Field(min_length=6, max_length=32)
    real_name: str = Field(min_length=1, max_length=50)
    reader_type_id: Optional[int] = Field(default=None, gt=0)
    reader_type_code: Optional[str] = Field(default=None, min_length=1, max_length=30)
    phone: Optional[str] = Field(default=None, max_length=20)
    email: Optional[str] = Field(default=None, max_length=100)

    @model_validator(mode="after")
    def validate_reader_type(self):
        if (self.reader_type_id is None) == (self.reader_type_code is None):
            raise ValueError("reader_type_id 和 reader_type_code 必须且只能填写一个")
        if not self.username.strip():
            raise ValueError("username 不能为空")
        if not self.real_name.strip():
            raise ValueError("real_name 不能为空")
        return self


class ReaderUpdate(BaseModel):
    """PUT /api/users/readers/{user_id}；只更新请求体中实际出现的字段。"""
    model_config = ConfigDict(extra="forbid")

    real_name: Optional[str] = Field(default=None, min_length=1, max_length=50)
    phone: Optional[str] = Field(default=None, max_length=20)
    email: Optional[str] = Field(default=None, max_length=100)
    reader_type_id: Optional[int] = Field(default=None, gt=0)
    reader_type_code: Optional[str] = Field(default=None, min_length=1, max_length=30)

    @model_validator(mode="after")
    def validate_update_fields(self):
        supplied = self.model_fields_set
        if not supplied:
            raise ValueError("至少提供一个需要修改的字段")
        if "reader_type_id" in supplied and "reader_type_code" in supplied:
            raise ValueError("reader_type_id 和 reader_type_code 不能同时填写")
        if "real_name" in supplied and (self.real_name is None or not self.real_name.strip()):
            raise ValueError("real_name 不能为空")
        if "reader_type_id" in supplied and self.reader_type_id is None:
            raise ValueError("reader_type_id 不能为空")
        if "reader_type_code" in supplied and not self.reader_type_code:
            raise ValueError("reader_type_code 不能为空")
        return self


class ReaderStatusUpdate(BaseModel):
    model_config = ConfigDict(extra="forbid")
    status: Literal["active", "disabled"]


class ReaderPasswordReset(BaseModel):
    model_config = ConfigDict(extra="forbid")
    new_password: str = Field(min_length=6, max_length=32)
