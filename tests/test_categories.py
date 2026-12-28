"""
读者类型（2.4）与图书分类（3.1 ~ 3.4）接口测试。

测试数据库由 tests/conftest.py 统一指定（SQLite 文件库），不依赖 MySQL。
"""
import pytest
from fastapi.testclient import TestClient

from database import Base, SessionLocal, engine
import models  # noqa: F401  导入后所有模型才会注册到 Base
from main import app
from models.book import Book
from models.reader_type import ReaderType
from models.user import User
from services.auth_service import hash_password


@pytest.fixture()
def client():
    """每个测试前重建表并插入基础数据：3 种读者类型、1 个管理员、1 个读者。"""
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
             real_name="张三", role="reader", reader_type_id=1, status="active"),
    ])
    db.commit()
    db.close()
    yield TestClient(app)


def login(client, username, password):
    return client.post("/api/auth/login", json={"username": username, "password": password})


def admin_headers(client):
    token = login(client, "admin", "admin123").json()["data"]["token"]
    return {"Authorization": f"Bearer {token}"}


def reader_headers(client):
    token = login(client, "reader001", "123456").json()["data"]["token"]
    return {"Authorization": f"Bearer {token}"}


# ---------------------------------------------------------------- 2.4 读者类型

def test_reader_types_requires_login(client):
    resp = client.get("/api/reader-types")
    assert resp.status_code == 401


def test_reader_types_list(client):
    # 读者也可以查询（文档 2.4：已登录用户）
    resp = client.get("/api/reader-types", headers=reader_headers(client))
    assert resp.status_code == 200
    body = resp.json()
    assert body["code"] == 200 and body["message"] == "查询成功"
    items = body["data"]
    assert [t["type_code"] for t in items] == ["undergraduate", "postgraduate", "teacher"]
    assert items[0] == {
        "reader_type_id": 1, "type_code": "undergraduate", "type_name": "本科生",
        "max_borrow_count": 5, "loan_days": 30, "max_renew_count": 1,
    }


# ---------------------------------------------------------------- 3.1 ~ 3.4 分类

def test_category_crud_flow(client):
    admin = admin_headers(client)
    reader = reader_headers(client)

    # 3.2 添加分类
    resp = client.post("/api/categories", headers=admin,
                       json={"category_name": "计算机", "description": "计算机相关图书"})
    assert resp.status_code == 200
    assert resp.json()["message"] == "添加成功"
    cat = resp.json()["data"]
    assert cat["category_id"] == 1
    assert cat["category_name"] == "计算机"
    assert cat["description"] == "计算机相关图书"
    assert cat["created_at"]  # 非空时间字符串

    # 3.1 查询分类列表（读者也可以查）
    resp = client.get("/api/categories", headers=reader)
    assert resp.status_code == 200
    assert [c["category_name"] for c in resp.json()["data"]] == ["计算机"]

    # 3.3 修改分类（改名 + 显式传 null 清空描述）
    resp = client.put("/api/categories/1", headers=admin,
                      json={"category_name": "计算机科学", "description": None})
    assert resp.status_code == 200
    assert resp.json()["message"] == "修改成功"
    assert resp.json()["data"]["category_name"] == "计算机科学"
    assert resp.json()["data"]["description"] is None

    # 3.4 删除空分类
    resp = client.delete("/api/categories/1", headers=admin)
    assert resp.status_code == 200
    assert resp.json() == {"code": 200, "message": "删除成功", "data": None}
    assert client.get("/api/categories", headers=admin).json()["data"] == []


def test_category_name_validation(client):
    admin = admin_headers(client)

    # 空名称 / 纯空格 → 400
    resp = client.post("/api/categories", headers=admin, json={"category_name": "   "})
    assert resp.status_code == 400
    assert resp.json()["message"] == "分类名称不能为空"

    # 超长名称 → 422（Pydantic 校验）
    resp = client.post("/api/categories", headers=admin, json={"category_name": "长" * 51})
    assert resp.status_code == 422

    # 重复名称 → 400
    client.post("/api/categories", headers=admin, json={"category_name": "文学"})
    resp = client.post("/api/categories", headers=admin, json={"category_name": "文学"})
    assert resp.status_code == 400
    assert resp.json()["message"] == "分类名称已存在"

    # 修改成其他分类已用的名字 → 400
    client.post("/api/categories", headers=admin, json={"category_name": "历史"})
    resp = client.put("/api/categories/2", headers=admin, json={"category_name": "文学"})
    assert resp.status_code == 400
    assert resp.json()["message"] == "分类名称已存在"

    # 修改不存在的分类 → 404
    resp = client.put("/api/categories/999", headers=admin, json={"category_name": "随便"})
    assert resp.status_code == 404
    assert resp.json()["message"] == "分类不存在"

    # 删除不存在的分类 → 404
    resp = client.delete("/api/categories/999", headers=admin)
    assert resp.status_code == 404


def test_category_permissions(client):
    reader = reader_headers(client)

    # 未登录
    assert client.get("/api/categories").status_code == 401
    assert client.post("/api/categories", json={"category_name": "x"}).status_code == 401

    # 读者不能增 / 改 / 删
    assert client.post("/api/categories", headers=reader,
                       json={"category_name": "x"}).status_code == 403
    assert client.put("/api/categories/1", headers=reader,
                      json={"category_name": "x"}).status_code == 403
    assert client.delete("/api/categories/1", headers=reader).status_code == 403


def test_delete_category_with_books_rejected(client):
    """分类下仍有图书（即使已下架）时不能删除。"""
    admin = admin_headers(client)
    client.post("/api/categories", headers=admin, json={"category_name": "计算机"})

    db = SessionLocal()
    db.add_all([
        Book(title="计算机网络", author="谢希仁", category_id=1, total_stock=5, available_stock=3),
        Book(title="旧版教材", author="某人", category_id=1, total_stock=1, available_stock=1,
             status="off_shelf"),
    ])
    db.commit()
    db.close()

    resp = client.delete("/api/categories/1", headers=admin)
    assert resp.status_code == 400
    assert resp.json()["message"] == "该分类下仍有 2 本图书，无法删除"

    # 分类还在
    assert len(client.get("/api/categories", headers=admin).json()["data"]) == 1
