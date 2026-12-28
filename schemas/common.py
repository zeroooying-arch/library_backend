"""
通用响应结构。

所有接口成功时都返回：
    {"code": 200, "message": "…", "data": …}
失败时由 main.py 的全局异常处理器统一包装成 {"code": ..., "message": ..., "data": null}。

分页接口的 data 统一为：
    {"total": 总数, "page": 页码, "page_size": 每页数量, "items": [...]}

ApiResponse 是统一响应的 Pydantic 模型，接口上用
    response_model=ApiResponse[XxxOut]
来声明"整个响应是 {code, message, data} 外壳，data 里面是 XxxOut"，
这样 Swagger 文档能显示完整结构，返回前 FastAPI 还会按 Schema 校验和序列化。
ok() 仍然是构造成功响应体的工具函数（返回普通 dict），两者配合使用。
"""
from typing import Any, Generic, Optional, TypeVar

from pydantic import BaseModel

T = TypeVar("T")


class ApiResponse(BaseModel, Generic[T]):
    """统一响应外壳：{"code": 200, "message": "...", "data": ...}。"""

    code: int = 200
    message: str = "操作成功"
    data: Optional[T] = None


def ok(data: Any = None, message: str = "操作成功") -> dict:
    """构造统一格式的成功响应体（接口里直接 return ok(...)）。"""
    return {"code": 200, "message": message, "data": data}
