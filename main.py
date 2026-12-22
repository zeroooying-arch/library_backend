"""
FastAPI 应用入口。

职责：
1. 创建 FastAPI 实例（Swagger 文档在 /docs）。
2. 全局异常处理：把 HTTPException、参数校验错误、未知异常全部包装成
   统一格式 {"code": ..., "message": ..., "data": null}（接口文档 1.4 / 1.5）。
3. 注册 CORS 与各模块路由。

当前已注册：登录认证、读者账户管理（C）、统计（C）。
其他模块由 B 按开发进度继续注册；预约模块为二期。
"""
from fastapi import FastAPI, Request
from fastapi.exceptions import RequestValidationError
from fastapi.middleware.cors import CORSMiddleware
from fastapi.responses import JSONResponse
from starlette.exceptions import HTTPException as StarletteHTTPException

from routers import auth, stats, users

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
    """兜底异常 → 500，不把内部报错细节返回给前端。"""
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
app.include_router(users.router)
app.include_router(stats.router)
