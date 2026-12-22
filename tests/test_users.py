"""第七部分读者账户接口测试（SQLite 临时库）。"""
import os
os.environ["DATABASE_URL"] = "sqlite:///./tests/test_users.db"
os.environ["JWT_SECRET_KEY"] = "test-secret-key"

import pytest
from fastapi.testclient import TestClient

from database import Base, SessionLocal, engine
import models  # noqa: F401
from main import app
from models.reader_type import ReaderType
from models.user import User
from services.auth_service import hash_password


@pytest.fixture()
def client():
    Base.metadata.drop_all(engine)
    Base.metadata.create_all(engine)
    db = SessionLocal()
    db.add_all([
        ReaderType(reader_type_id=1, type_code="undergraduate", type_name="本科生",
                   max_borrow_count=5, loan_days=30, max_renew_count=1),
        ReaderType(reader_type_id=2, type_code="postgraduate", type_name="研究生",
                   max_borrow_count=8, loan_days=45, max_renew_count=1),
        User(username="admin", password_hash=hash_password("admin123"),
             real_name="管理员", role="admin", reader_type_id=None, status="active"),
        User(username="reader001", password_hash=hash_password("123456"),
             real_name="张三", role="reader", reader_type_id=1, status="active"),
    ])
    db.commit()
    db.close()
    return TestClient(app)


def auth_headers(client):
    response = client.post("/api/auth/login",
                           json={"username": "admin", "password": "admin123"})
    token = response.json()["data"]["token"]
    return {"Authorization": f"Bearer {token}"}


def test_reader_management_flow(client):
    headers = auth_headers(client)

    # 管理员创建读者
    response = client.post("/api/users/readers", headers=headers, json={
        "username": "reader002", "password": "123456",
        "real_name": "李四", "reader_type_code": "postgraduate"
    })
    assert response.status_code == 200
    data = response.json()["data"]
    assert data["role"] == "reader"
    assert data["reader_type_code"] == "postgraduate"
    assert "password_hash" not in data

    user_id = data["user_id"]

    # 列表与关键词筛选
    response = client.get("/api/users/readers?keyword=李四", headers=headers)
    assert response.status_code == 200
    assert response.json()["data"]["total"] == 1

    # 修改读者资料
    response = client.put(f"/api/users/readers/{user_id}", headers=headers,
                          json={"real_name": "李四改", "phone": "13800000000"})
    assert response.status_code == 200
    assert response.json()["data"]["real_name"] == "李四改"

    # 禁用后无法登录
    response = client.put(f"/api/users/readers/{user_id}/status", headers=headers,
                          json={"status": "disabled"})
    assert response.status_code == 200
    assert client.post("/api/auth/login",
                       json={"username": "reader002", "password": "123456"}).status_code == 403

    # 重置密码后，新密码可登录
    response = client.put(f"/api/users/readers/{user_id}/reset-password",
                          headers=headers, json={"new_password": "654321"})
    assert response.status_code == 200
    # 先重新启用
    client.put(f"/api/users/readers/{user_id}/status", headers=headers,
               json={"status": "active"})
    assert client.post("/api/auth/login",
                       json={"username": "reader002", "password": "654321"}).status_code == 200


def test_reader_endpoints_require_admin(client):
    response = client.post("/api/auth/login",
                           json={"username": "reader001", "password": "123456"})
    token = response.json()["data"]["token"]
    response = client.get("/api/users/readers",
                          headers={"Authorization": f"Bearer {token}"})
    assert response.status_code == 403
