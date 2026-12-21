"""
通用响应结构。

所有接口成功时都返回：
    {"code": 200, "message": "…", "data": …}
失败时由 main.py 的全局异常处理器统一包装成 {"code": ..., "message": ..., "data": null}。

分页接口的 data 统一为：
    {"total": 总数, "page": 页码, "page_size": 每页数量, "items": [...]}
"""
from typing import Any


def ok(data: Any = None, message: str = "操作成功") -> dict:
    """构造统一格式的成功响应体（接口里直接 return ok(...)）。"""
    return {"code": 200, "message": message, "data": data}
