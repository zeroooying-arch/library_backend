"""
登录认证模块冒烟测试。

测试数据库由 tests/conftest.py 决定：
- .env 里配了 TEST_DATABASE_URL 就用 MySQL 测试库（如 library_test）；
- 没配则自动退回 SQLite 文件库（Python 自带，无需安装）。

运行方式（在 library_backend 目录下）：
    pytest tests/test_auth.py -v
"""
import pytest
from fastapi.testclient import TestClient

from database import Base, SessionLocal, engine
import models  # noqa: F401  导入后所有模型才会注册到 Base
from main import app
from models.reader_type import ReaderType
from models.user import User
from services.auth_service import hash_password


@pytest.fixture()
def client():
    """每个测试前重建表并插入测试数据，测试之间互不影响。"""
    Base.metadata.drop_all(engine)
    Base.metadata.create_all(engine)

    db = SessionLocal()
    db.add_all([
        ReaderType(reader_type_id=1, type_code="undergraduate", type_name="本科生",
                   max_borrow_count=5, loan_days=30, max_renew_count=1),
        ReaderType(reader_type_id=2, type_code="postgraduate", type_name="研究生",
                   max_borrow_count=8, loan_days=45, max_renew_count=1),
        ReaderType(reader_type_id=3, type_code="teacher", type_name="教师",
                   max_borrow_count=10, loan_days=60, max_renew_count=1),
        User(username="admin", password_hash=hash_password("admin123"),
             real_name="管理员", role="admin", reader_type_id=None, status="active"),
        User(username="reader001", password_hash=hash_password("123456"),
             real_name="张三", role="reader", reader_type_id=1,
             phone="13800000000", status="active"),
        User(username="disabled01", password_hash=hash_password("123456"),
             real_name="停用读者", role="reader", reader_type_id=1, status="disabled"),
    ])
    db.commit()
    db.close()
    yield TestClient(app)


def login(client, username, password):
    return client.post("/api/auth/login", json={"username": username, "password": password})


def test_login_reader_success(client):
    resp = login(client, "reader001", "123456")
    assert resp.status_code == 200
    body = resp.json()
    assert body["code"] == 200 and body["message"] == "登录成功"
    data = body["data"]
    assert data["token_type"] == "Bearer"
    assert data["expires_in"] == 86400
    assert data["token"]
    user = data["user"]
    assert user["real_name"] == "张三"
    assert user["role"] == "reader"
    assert user["reader_type_code"] == "undergraduate"
    assert user["reader_type_name"] == "本科生"
    assert "password_hash" not in user  # 密码哈希绝不能出现在返回里


def test_login_admin_has_no_reader_type(client):
    resp = login(client, "admin", "admin123")
    assert resp.status_code == 200
    user = resp.json()["data"]["user"]
    assert user["role"] == "admin"
    assert user["reader_type_code"] is None and user["reader_type_name"] is None


def test_login_wrong_password(client):
    resp = login(client, "reader001", "wrong")
    assert resp.status_code == 400
    assert resp.json() == {"code": 400, "message": "账号或密码错误", "data": None}


def test_login_unknown_user(client):
    resp = login(client, "nobody", "123456")
    assert resp.status_code == 400
    assert resp.json()["message"] == "账号或密码错误"


def test_login_disabled_account(client):
    resp = login(client, "disabled01", "123456")
    assert resp.status_code == 403
    assert resp.json()["message"] == "账号已被停用，请联系管理员"


def test_login_missing_field(client):
    resp = client.post("/api/auth/login", json={"username": "reader001"})
    assert resp.status_code == 422
    assert resp.json()["code"] == 422
    assert resp.json()["data"] is None


def test_me_without_token(client):
    resp = client.get("/api/auth/me")
    assert resp.status_code == 401
    assert resp.json() == {"code": 401, "message": "未登录或登录已过期", "data": None}


def test_me_with_invalid_token(client):
    resp = client.get("/api/auth/me", headers={"Authorization": "Bearer not-a-real-token"})
    assert resp.status_code == 401
    assert resp.json()["code"] == 401


def test_me_success(client):
    token = login(client, "reader001", "123456").json()["data"]["token"]
    resp = client.get("/api/auth/me", headers={"Authorization": f"Bearer {token}"})
    assert resp.status_code == 200
    assert resp.json()["data"]["username"] == "reader001"


def test_change_password_flow(client):
    token = login(client, "reader001", "123456").json()["data"]["token"]
    headers = {"Authorization": f"Bearer {token}"}

    # 原密码错误
    resp = client.put("/api/auth/password", headers=headers,
                      json={"old_password": "wrong", "new_password": "654321"})
    assert resp.status_code == 400
    assert resp.json()["message"] == "原密码错误"

    # 新旧密码相同
    resp = client.put("/api/auth/password", headers=headers,
                      json={"old_password": "123456", "new_password": "123456"})
    assert resp.status_code == 400
    assert resp.json()["message"] == "新密码不能与原密码相同"

    # 新密码太短（Pydantic 校验 → 422）
    resp = client.put("/api/auth/password", headers=headers,
                      json={"old_password": "123456", "new_password": "123"})
    assert resp.status_code == 422

    # 正常修改
    resp = client.put("/api/auth/password", headers=headers,
                      json={"old_password": "123456", "new_password": "654321"})
    assert resp.status_code == 200

    # 旧密码不能再登录，新密码可以
    assert login(client, "reader001", "123456").status_code == 400
    assert login(client, "reader001", "654321").status_code == 200


def test_login_response_matches_login_schema(client):
    """登录响应的 data 能被 LoginData Schema 完整校验；字段名保持 token 不变。"""
    import re

    from schemas.auth import LoginData

    resp = login(client, "reader001", "123456")
    assert resp.status_code == 200
    raw = resp.json()["data"]
    assert "token" in raw and "access_token" not in raw  # Qt 端约定：字段名是 token

    data = LoginData.model_validate(raw)
    assert data.token == raw["token"]
    assert data.token_type == "Bearer"
    assert data.expires_in == 86400
    assert data.user.username == "reader001"
    # created_at 来自数据库，应为非空的时间字符串
    assert isinstance(data.user.created_at, str)
    assert re.fullmatch(r"\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}", data.user.created_at)


def test_reader_rules_included_in_user_object(client):
    """用户对象带上本人读者类型的借阅规则（个人信息页用）；管理员为 null。"""
    token = login(client, "reader001", "123456").json()["data"]["token"]
    user = client.get("/api/auth/me", headers={"Authorization": f"Bearer {token}"}).json()["data"]
    assert user["reader_type_code"] == "undergraduate"
    assert user["max_borrow_count"] == 5
    assert user["loan_days"] == 30
    assert user["max_renew_count"] == 1

    # 登录响应里的 user 与 /me 结构相同，同样带规则字段
    login_user = login(client, "reader001", "123456").json()["data"]["user"]
    assert login_user["max_borrow_count"] == 5
    assert login_user["loan_days"] == 30
    assert login_user["max_renew_count"] == 1

    # 管理员没有读者类型 → 三个字段为 null
    admin_token = login(client, "admin", "admin123").json()["data"]["token"]
    admin = client.get("/api/auth/me", headers={"Authorization": f"Bearer {admin_token}"}).json()["data"]
    assert admin["max_borrow_count"] is None
    assert admin["loan_days"] is None
    assert admin["max_renew_count"] is None
