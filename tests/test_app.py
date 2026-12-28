"""
应用级测试：全局异常处理（日志 + 不泄露内部信息）、统一响应 Schema、配置必填校验。

运行方式（在 library_backend 目录下）：
    pytest tests/test_app.py -v
"""
import logging

import pytest
from fastapi.testclient import TestClient
from pydantic import ValidationError

from config import Settings
from main import app


# 仅测试用的路由：模拟一个未预料到的内部异常（真实接口里不会有这个路径）
@app.get("/api/_test_boom", include_in_schema=False)
def _test_boom():
    raise RuntimeError("内部错误细节 secret-db-password-xyz 不应该出现在响应里")


def test_unknown_exception_returns_unified_500_and_logs(caplog):
    client = TestClient(app, raise_server_exceptions=False)
    with caplog.at_level(logging.ERROR):
        resp = client.get("/api/_test_boom")

    # 1) 响应体是统一格式的固定文案
    assert resp.status_code == 500
    assert resp.json() == {"code": 500, "message": "服务器内部错误", "data": None}
    # 2) 不向客户端泄露内部异常信息 / 堆栈
    assert "secret-db-password-xyz" not in resp.text
    assert "Traceback" not in resp.text
    # 3) 异常堆栈已写入服务端日志（便于排查）
    error_records = [r for r in caplog.records if r.levelno >= logging.ERROR]
    assert any("未处理异常" in r.getMessage() for r in error_records)
    assert any(r.exc_info and r.exc_info[1] is not None for r in error_records)


def test_openapi_declares_unified_response_schemas():
    """response_model 真的挂上了：OpenAPI 里能看到统一外壳和登录/用户 Schema。"""
    client = TestClient(app)
    spec = client.get("/openapi.json").json()
    schemas = spec["components"]["schemas"]
    assert any(name.startswith("ApiResponse") for name in schemas)  # 统一响应外壳
    assert "LoginData" in schemas                                   # 登录响应 data
    assert "UserOut" in schemas                                     # 用户对象
    schema_ref = spec["paths"]["/api/auth/login"]["post"]["responses"]["200"]["content"]["application/json"]["schema"]
    assert "ApiResponse" in str(schema_ref)


def test_settings_missing_required_fields_fails(monkeypatch):
    """DATABASE_URL / JWT_SECRET_KEY 没有默认值：不读 .env 且清掉环境变量时应报错。"""
    monkeypatch.delenv("DATABASE_URL", raising=False)
    monkeypatch.delenv("JWT_SECRET_KEY", raising=False)
    with pytest.raises(ValidationError) as exc_info:
        Settings(_env_file=None)
    message = str(exc_info.value)
    assert "DATABASE_URL" in message and "JWT_SECRET_KEY" in message


def test_settings_can_be_built_from_env(monkeypatch):
    monkeypatch.setenv("DATABASE_URL", "mysql+pymysql://u:p@127.0.0.1:3306/library")
    monkeypatch.setenv("JWT_SECRET_KEY", "some-long-random-secret")
    s = Settings(_env_file=None)
    assert s.DATABASE_URL.startswith("mysql+pymysql://")
    assert s.JWT_SECRET_KEY == "some-long-random-secret"
