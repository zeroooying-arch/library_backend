"""
图书管理（4.1 ~ 4.5）接口测试。

测试数据库由 tests/conftest.py 统一指定（SQLite 文件库），不依赖 MySQL。
"""
import pytest
from fastapi.testclient import TestClient

from database import Base, SessionLocal, engine
import models  # noqa: F401  导入后所有模型才会注册到 Base
from main import app
from models.book import Book
from models.category import Category
from models.reader_type import ReaderType
from models.user import User
from services.auth_service import hash_password


@pytest.fixture()
def client():
    """每个测试前重建表并插入基础数据：读者类型、管理员、读者、两个分类。"""
    Base.metadata.drop_all(engine)
    Base.metadata.create_all(engine)

    db = SessionLocal()
    db.add_all([
        ReaderType(reader_type_id=1, type_code="undergraduate", type_name="本科生",
                   max_borrow_count=5, loan_days=30, max_renew_count=1),
        User(username="admin", password_hash=hash_password("admin123"),
             real_name="管理员", role="admin", reader_type_id=None, status="active"),
        User(username="reader001", password_hash=hash_password("123456"),
             real_name="张三", role="reader", reader_type_id=1, status="active"),
        Category(category_id=1, category_name="计算机", description="计算机相关图书"),
        Category(category_id=2, category_name="文学"),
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


def make_book(client, headers, **overrides):
    """用合法默认值添加一本书，overrides 覆盖个别字段。"""
    body = {
        "isbn": "9787111111111",
        "title": "计算机网络",
        "author": "谢希仁",
        "publisher": "电子工业出版社",
        "publish_date": "2021-06-01",
        "category_id": 1,
        "price": 59.0,
        "total_stock": 5,
        "description": "计算机网络相关教材",
    }
    body.update(overrides)
    return client.post("/api/books", headers=headers, json=body)


# ---------------------------------------------------------------- 4.3 / 4.2 添加与详情

def test_create_book_and_get_detail(client):
    admin = admin_headers(client)

    resp = make_book(client, admin)
    assert resp.status_code == 200
    assert resp.json()["message"] == "添加成功"
    book = resp.json()["data"]
    assert book["book_id"] == 1
    assert book["title"] == "计算机网络"
    assert book["category_name"] == "计算机"
    assert book["publish_date"] == "2021-06-01"
    assert book["price"] == 59.0
    assert book["total_stock"] == 5
    assert book["available_stock"] == 5          # 新增时可借库存 = 总库存
    assert book["status"] == "active"
    assert book["description"] == "计算机网络相关教材"
    assert book["created_at"] and book["updated_at"]

    # 4.2 读者也可以查详情
    resp = client.get("/api/books/1", headers=reader_headers(client))
    assert resp.status_code == 200
    assert resp.json()["data"]["description"] == "计算机网络相关教材"

    # 不存在的图书 → 404
    resp = client.get("/api/books/999", headers=admin)
    assert resp.status_code == 404
    assert resp.json()["message"] == "图书不存在"


def test_create_book_validation(client):
    admin = admin_headers(client)

    # 缺必填字段 → 422
    assert client.post("/api/books", headers=admin, json={"title": "x", "author": "y"}).status_code == 422
    # 纯空格书名 / 作者 → 400
    assert make_book(client, admin, title="   ").json()["message"] == "书名不能为空"
    assert make_book(client, admin, author="  ").json()["message"] == "作者不能为空"
    # 分类不存在 → 400
    resp = make_book(client, admin, category_id=99)
    assert resp.status_code == 400
    assert resp.json()["message"] == "分类不存在"
    # ISBN 重复 → 400
    assert make_book(client, admin).status_code == 200
    resp = make_book(client, admin, title="另一本书")
    assert resp.status_code == 400
    assert resp.json()["message"] == "ISBN 已存在"
    # ISBN 为空：多本书都可以不填（存 NULL，不冲突）
    assert make_book(client, admin, isbn=None, title="书A").status_code == 200
    assert make_book(client, admin, isbn="", title="书B").status_code == 200
    # 负数库存 / 负数价格 → 422
    assert make_book(client, admin, isbn=None, total_stock=-1).status_code == 422
    assert make_book(client, admin, isbn=None, price=-0.01).status_code == 422

    # 权限：读者不能添加，未登录 401
    assert make_book(client, reader_headers(client), isbn="x1").status_code == 403
    assert client.post("/api/books", json={"title": "x"}).status_code == 401


# ---------------------------------------------------------------- 4.1 列表查询

def test_list_books_filters_and_pagination(client):
    admin = admin_headers(client)
    reader = reader_headers(client)
    make_book(client, admin)  # id=1 计算机网络
    make_book(client, admin, isbn=None, title="三体", author="刘慈欣",
              publisher="重庆出版社", category_id=2, total_stock=3)
    make_book(client, admin, isbn="9787111111112", title="C语言程序设计",
              author="谭浩强", publisher="清华大学出版社", total_stock=2)

    # 默认列表：按 book_id 升序；列表项不含 description / created_at / updated_at
    resp = client.get("/api/books", headers=reader)
    data = resp.json()["data"]
    assert data["total"] == 3 and data["page"] == 1 and data["page_size"] == 10
    assert [b["title"] for b in data["items"]] == ["计算机网络", "三体", "C语言程序设计"]
    assert "description" not in data["items"][0]
    assert "created_at" not in data["items"][0]
    assert data["items"][1]["category_name"] == "文学"

    # 关键词：书名 / 作者 / ISBN / 出版社
    assert client.get("/api/books?keyword=计算机", headers=reader).json()["data"]["total"] == 1
    assert client.get("/api/books?keyword=刘慈欣", headers=reader).json()["data"]["total"] == 1
    assert client.get("/api/books?keyword=9787111111112", headers=reader).json()["data"]["total"] == 1
    assert client.get("/api/books?keyword=清华", headers=reader).json()["data"]["total"] == 1
    assert client.get("/api/books?keyword=不存在的词", headers=reader).json()["data"]["total"] == 0

    # 分类筛选
    assert client.get("/api/books?category_id=1", headers=reader).json()["data"]["total"] == 2

    # 分页
    page2 = client.get("/api/books?page=2&page_size=2", headers=reader).json()["data"]
    assert page2["total"] == 3
    assert [b["title"] for b in page2["items"]] == ["C语言程序设计"]

    # 下架一本后：管理员可按 status 筛选，读者永远只能看到上架图书
    assert client.delete("/api/books/3", headers=admin).status_code == 200
    assert client.get("/api/books", headers=admin).json()["data"]["total"] == 3
    assert client.get("/api/books?status=active", headers=admin).json()["data"]["total"] == 2
    assert client.get("/api/books?status=off_shelf", headers=admin).json()["data"]["total"] == 1
    assert client.get("/api/books?status=bad", headers=admin).status_code == 400
    # 读者即使传 status=off_shelf 也只能看到上架的 2 本
    reader_items = client.get("/api/books?status=off_shelf", headers=reader).json()["data"]["items"]
    assert len(reader_items) == 2 and all(b["status"] == "active" for b in reader_items)


# ---------------------------------------------------------------- 4.4 修改图书

def test_update_book_partial_and_stock_rule(client):
    admin = admin_headers(client)
    make_book(client, admin)  # id=1, total=5, available=5

    # 模拟已借出 2 本（借阅模块还没实现，直接改库里的 available_stock）
    db = SessionLocal()
    book = db.get(Book, 1)
    book.available_stock = 3
    db.commit()
    db.close()

    # 改总库存：已借出 2 本，新总库存 2 → 可借库存重算为 0
    resp = client.put("/api/books/1", headers=admin, json={"total_stock": 2})
    assert resp.status_code == 200
    assert resp.json()["data"]["total_stock"] == 2
    assert resp.json()["data"]["available_stock"] == 0

    # 新总库存小于已借出数量 → 400
    resp = client.put("/api/books/1", headers=admin, json={"total_stock": 1})
    assert resp.status_code == 400
    assert resp.json()["message"] == "总库存不能小于已借出数量（2 本）"

    # 部分更新：只改价格和出版社，其他字段不变
    resp = client.put("/api/books/1", headers=admin, json={"price": 66.5, "publisher": "新出版社"})
    data = resp.json()["data"]
    assert data["price"] == 66.5 and data["publisher"] == "新出版社"
    assert data["title"] == "计算机网络" and data["total_stock"] == 2

    # ISBN 修改 / 清空
    make_book(client, admin, isbn="9780000000001", title="书X").status_code == 200
    resp = client.put("/api/books/1", headers=admin, json={"isbn": "9780000000001"})
    assert resp.status_code == 400 and resp.json()["message"] == "ISBN 已存在"
    resp = client.put("/api/books/1", headers=admin, json={"isbn": None})
    assert resp.status_code == 200 and resp.json()["data"]["isbn"] is None

    # 通过 PUT 下架 / 重新上架；非法状态 → 422
    assert client.put("/api/books/1", headers=admin,
                      json={"status": "off_shelf"}).json()["data"]["status"] == "off_shelf"
    assert client.get("/api/books/1", headers=reader_headers(client)).status_code == 404  # 读者不可见
    assert client.get("/api/books/1", headers=admin).status_code == 200                    # 管理员可见
    assert client.put("/api/books/1", headers=admin, json={"status": "active"}).status_code == 200
    assert client.put("/api/books/1", headers=admin, json={"status": "bad"}).status_code == 422

    # 其他校验
    assert client.put("/api/books/1", headers=admin, json={"title": "   "}).status_code == 400
    assert client.put("/api/books/1", headers=admin, json={"category_id": 99}).status_code == 400
    assert client.put("/api/books/999", headers=admin, json={"price": 1}).status_code == 404
    assert client.put("/api/books/1", headers=reader_headers(client),
                      json={"price": 1}).status_code == 403


# ---------------------------------------------------------------- 4.5 下架（软删除）

def test_delete_book_soft_delete_and_reshelve(client):
    admin = admin_headers(client)
    reader = reader_headers(client)
    make_book(client, admin)  # id=1

    # 下架
    resp = client.delete("/api/books/1", headers=admin)
    assert resp.status_code == 200
    assert resp.json() == {"code": 200, "message": "下架成功", "data": None}

    # 重复下架 → 400
    resp = client.delete("/api/books/1", headers=admin)
    assert resp.status_code == 400
    assert resp.json()["message"] == "图书已处于下架状态"

    # 记录并未物理删除：管理员仍能查到，状态为 off_shelf
    detail = client.get("/api/books/1", headers=admin).json()["data"]
    assert detail["status"] == "off_shelf"
    assert detail["title"] == "计算机网络"

    # 读者看不到已下架图书
    assert client.get("/api/books/1", headers=reader).status_code == 404

    # 重新上架后读者又能看到
    assert client.put("/api/books/1", headers=admin, json={"status": "active"}).status_code == 200
    assert client.get("/api/books/1", headers=reader).status_code == 200

    # 权限与 404
    assert client.delete("/api/books/1", headers=reader).status_code == 403
    assert client.delete("/api/books/999", headers=admin).status_code == 404
    assert client.delete("/api/books/1").status_code == 401
