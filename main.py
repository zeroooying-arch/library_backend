"""
FastAPI 应用入口。

职责：
1. 创建 FastAPI 实例（Swagger 文档在 /docs）。
2. 全局异常处理：把 HTTPException、参数校验错误、未知异常全部包装成
   统一格式 {"code": ..., "message": ..., "data": null}（接口文档 1.4 / 1.5）。
   未知异常（500）会把完整堆栈写入服务端日志便于排查，但响应体只返回固定文案，
   不向客户端泄露堆栈、SQL、数据库密码等内部信息。
3. 注册 CORS 与各模块路由。

当前已注册：登录认证、读者类型、图书分类、图书管理、借阅与逾期、读者账户管理（C）、统计（C）。
预约模块为二期。
"""
import logging

from fastapi import FastAPI, Request
from fastapi.exceptions import RequestValidationError
from fastapi.middleware.cors import CORSMiddleware
from fastapi.responses import JSONResponse
from starlette.exceptions import HTTPException as StarletteHTTPException

from routers import auth, books, borrow, categories, reader_types, stats, users

logger = logging.getLogger(__name__)

# 如果运行环境（如 uvicorn）还没有配置日志，给一个基础控制台输出，保证 500 堆栈能看到
if not logging.getLogger().handlers:
    logging.basicConfig(
        level=logging.INFO,
        format="%(asctime)s %(levelname)s [%(name)s] %(message)s",
    )

app = FastAPI(
    title="图书管理系统 API",
    version="2.1",
    description="基于 Qt + FastAPI + MySQL 的图书管理系统后端。接口规范见 docs/API接口文档.md",
)

# 开发阶段允许任意来源跨域（Qt 客户端不受 CORS 限制，这里为后续调试页面保留）
app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_methods=["*"],
    allow_headers=["*"],
)


# ---------------------------------------------------------------- 全局异常处理

@app.exception_handler(StarletteHTTPException)
async def http_exception_handler(request: Request, exc: StarletteHTTPException):
    """业务代码 raise HTTPException(状态码, 提示语) 时，统一包装成响应格式。"""
    # 只记录 5xx 的 HTTPException（业务主动抛出的 4xx 属于正常流程，不刷日志）；
    # 只记方法、路径、detail，不记请求体/请求头（可能含密码、Token）
    if exc.status_code >= 500:
        logger.error(
            "HTTP %s %s %s -> %s",
            exc.status_code, request.method, request.url.path, exc.detail,
            exc_info=(type(exc), exc, exc.__traceback__),
        )
    return JSONResponse(
        status_code=exc.status_code,
        content={"code": exc.status_code, "message": str(exc.detail), "data": None},
    )


@app.exception_handler(RequestValidationError)
async def validation_exception_handler(request: Request, exc: RequestValidationError):
    """请求参数格式错误（缺字段、类型不对等）→ 422。"""
    first = exc.errors()[0]
    field = ".".join(str(x) for x in first["loc"] if x not in ("body", "query", "path"))
    return JSONResponse(
        status_code=422,
        content={"code": 422, "message": f"参数校验失败：{field} {first['msg']}", "data": None},
    )


@app.exception_handler(Exception)
async def generic_exception_handler(request: Request, exc: Exception):
    """兜底异常 → 500：堆栈写入服务端日志；响应只返回固定文案，不泄露内部信息。"""
    # 只记方法、路径和异常堆栈，不记请求体/请求头，避免把密码、JWT Token 写进日志
    logger.error(
        "未处理异常：%s %s",
        request.method, request.url.path,
        exc_info=(type(exc), exc, exc.__traceback__),
    )
    return JSONResponse(
        status_code=500,
        content={"code": 500, "message": "服务器内部错误", "data": None},
    )


# ---------------------------------------------------------------- 路由注册

@app.get("/api/health", tags=["系统"], summary="健康检查")
def health():
    """最简单的存活检查：联调时先用它确认后端已启动。"""
    return {"code": 200, "message": "服务运行正常", "data": {"status": "ok"}}


app.include_router(auth.router)
app.include_router(reader_types.router)
app.include_router(categories.router)
app.include_router(books.router)
app.include_router(borrow.router)
app.include_router(borrow.overdue_router)
app.include_router(users.router)
app.include_router(stats.router)
