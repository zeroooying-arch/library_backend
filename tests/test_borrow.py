"""
借阅（5.1~5.5）与逾期（6.1~6.2）接口测试。

测试数据库由 tests/conftest.py 统一指定（SQLite 文件库），不依赖 MySQL。
"""
from datetime import date, timedelta

import pytest
from fastapi.testclient import TestClient

from database import Base, SessionLocal, engine
import models  # noqa: F401  导入后所有模型才会注册到 Base
from main import app
from models.book import Book
from models.borrow_record import BorrowRecord
from models.category import Category
from models.reader_type import ReaderType
from models.user import User
from services.auth_service import hash_password

TODAY = date.today()


@pytest.fixture()
def client():
    """基础数据：3 种读者类型、管理员、2 个读者、2 个分类、3 本书（含 1 本下架）。"""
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
        User(username="reader002", password_hash=hash_password("123456"),
             real_name="王五", role="reader", reader_type_id=3, status="active"),
        Category(category_id=1, category_name="计算机"),
        Category(category_id=2, category_name="文学"),
        Book(book_id=1, title="计算机网络", author="谢希仁", category_id=1,
             total_stock=2, available_stock=2),
        Book(book_id=2, title="三体", author="刘慈欣", category_id=2,
             total_stock=1, available_stock=1),
        Book(book_id=3, title="旧版教材", author="某人", category_id=1,
             total_stock=1, available_stock=1, status="off_shelf"),
    ])
    db.commit()
    db.close()
    yield TestClient(app)


def login(client, username, password):
    return client.post("/api/auth/login", json={"username": username, "password": password})


def admin_headers(client):
    return {"Authorization": f"Bearer {login(client, 'admin', 'admin123').json()['data']['token']}"}


def reader1_headers(client):
    return {"Authorization": f"Bearer {login(client, 'reader001', '123456').json()['data']['token']}"}


def reader2_headers(client):
    return {"Authorization": f"Bearer {login(client, 'reader002', '123456').json()['data']['token']}"}


def add_record(user_id, book_id, borrow_date, due_date, status="borrowing",
               return_date=None, renew_count=0):
    """直接向数据库插入一条借阅记录（模拟历史借阅），返回 borrow_id。

    未归还（borrowing）的记录会同步把对应图书的可借库存减 1，保持库存数据自洽。
    """
    db = SessionLocal()
    record = BorrowRecord(user_id=user_id, book_id=book_id, borrow_date=borrow_date,
                          due_date=due_date, status=status,
                          return_date=return_date, renew_count=renew_count)
    db.add(record)
    if status == "borrowing":
        book = db.get(Book, book_id)
        book.available_stock -= 1
    db.commit()
    borrow_id = record.borrow_id
    db.close()
    return borrow_id


# ---------------------------------------------------------------- 5.1 借阅

def test_borrow_success_decrements_stock(client):
    r1 = reader1_headers(client)

    resp = client.post("/api/borrow-records", headers=r1, json={"book_id": 1})
    assert resp.status_code == 200
    assert resp.json()["message"] == "借阅成功"
    data = resp.json()["data"]
    assert data["borrow_id"] == 1
    assert data["book_id"] == 1
    assert data["book_title"] == "计算机网络"
    assert data["borrow_date"] == TODAY.isoformat()
    assert data["due_date"] == (TODAY + timedelta(days=30)).isoformat()  # 本科生 30 天
    assert data["status"] == "borrowing"
    assert data["renew_count"] == 0

    # 库存减 1
    book = client.get("/api/books/1", headers=r1).json()["data"]
    assert book["available_stock"] == 1 and book["total_stock"] == 2

    # 管理员不能代借；未登录 401
    assert client.post("/api/borrow-records", headers=admin_headers(client),
                       json={"book_id": 1}).status_code == 403
    assert client.post("/api/borrow-records", json={"book_id": 1}).status_code == 401

    # 记录已落库：我的借阅里能看到
    mine = client.get("/api/borrow-records/my", headers=r1).json()["data"]
    assert mine["total"] == 1
    assert mine["items"][0]["status"] == "borrowing"
    assert mine["items"][0]["return_date"] is None
    assert mine["items"][0]["overdue_days"] == 0


def test_borrow_book_checks(client):
    r1 = reader1_headers(client)
    r2 = reader2_headers(client)

    # 图书不存在 → 404
    resp = client.post("/api/borrow-records", headers=r1, json={"book_id": 999})
    assert resp.status_code == 404
    assert resp.json()["message"] == "图书不存在"

    # 已下架 → 400
    resp = client.post("/api/borrow-records", headers=r1, json={"book_id": 3})
    assert resp.status_code == 400
    assert resp.json()["message"] == "图书已下架，无法借阅"

    # 同一读者同一本书只能有一条未归还记录
    assert client.post("/api/borrow-records", headers=r1, json={"book_id": 1}).status_code == 200
    resp = client.post("/api/borrow-records", headers=r1, json={"book_id": 1})
    assert resp.status_code == 400
    assert resp.json()["message"] == "您已借阅该书且尚未归还"

    # 可借库存不足：三体只有 1 本，被 reader002 借走后 reader001 再借 → 400
    assert client.post("/api/borrow-records", headers=r2, json={"book_id": 2}).status_code == 200
    resp = client.post("/api/borrow-records", headers=r1, json={"book_id": 2})
    assert resp.status_code == 400
    assert resp.json()["message"] == "可借库存不足"


def test_borrow_max_limit_and_overdue_block(client):
    # 再加 5 本书（库存充足），让 reader001（上限 5 本）能够借满
    db = SessionLocal()
    db.add_all([
        Book(book_id=i, title=f"书{i}", author="某作者", category_id=1,
             total_stock=10, available_stock=10)
        for i in range(4, 9)
    ])
    db.commit()
    db.close()

    r1 = reader1_headers(client)
    r2 = reader2_headers(client)

    for book_id in (1, 4, 5, 6, 7):
        assert client.post("/api/borrow-records", headers=r1,
                           json={"book_id": book_id}).status_code == 200
    # 第 6 本 → 达到上限
    resp = client.post("/api/borrow-records", headers=r1, json={"book_id": 8})
    assert resp.status_code == 400
    assert resp.json()["message"] == "已达到最大借阅数量（5 本）"

    # 存在逾期未还图书的读者禁止借阅；归还逾期书后恢复资格
    overdue_id = add_record(3, 2, TODAY - timedelta(days=35), TODAY - timedelta(days=5))
    resp = client.post("/api/borrow-records", headers=r2, json={"book_id": 1})
    assert resp.status_code == 400
    assert resp.json()["message"] == "存在逾期未还图书，请先归还后再借阅"

    assert client.post(f"/api/borrow-records/{overdue_id}/return",
                       headers=admin_headers(client)).status_code == 200
    assert client.post("/api/borrow-records", headers=r2, json={"book_id": 1}).status_code == 200


def test_borrow_disabled_account_rejected(client):
    r1 = reader1_headers(client)
    db = SessionLocal()
    user = db.get(User, 2)
    user.status = "disabled"
    db.commit()
    db.close()
    resp = client.post("/api/borrow-records", headers=r1, json={"book_id": 1})
    assert resp.status_code == 403
    assert resp.json()["message"] == "账号已被停用，请联系管理员"


# ---------------------------------------------------------------- 5.4 归还确认

def test_return_book_flow(client):
    r1 = reader1_headers(client)
    admin = admin_headers(client)

    borrow_id = client.post("/api/borrow-records", headers=r1,
                            json={"book_id": 1}).json()["data"]["borrow_id"]

    # 归还成功：记录状态 + 库存回补
    resp = client.post(f"/api/borrow-records/{borrow_id}/return", headers=admin)
    assert resp.status_code == 200
    assert resp.json()["message"] == "归还成功"
    data = resp.json()["data"]
    assert data["status"] == "returned"
    assert data["return_date"] == TODAY.isoformat()
    assert data["user_id"] == 2 and data["username"] == "reader001" and data["real_name"] == "张三"
    assert data["book_title"] == "计算机网络"
    assert data["overdue_days"] == 0

    book = client.get("/api/books/1", headers=admin).json()["data"]
    assert book["available_stock"] == 2  # 库存回到 2

    # 不能重复归还
    resp = client.post(f"/api/borrow-records/{borrow_id}/return", headers=admin)
    assert resp.status_code == 400
    assert resp.json()["message"] == "该借阅记录已归还，不能重复归还"

    # 不存在 / 权限
    assert client.post("/api/borrow-records/999/return", headers=admin).status_code == 404
    assert client.post(f"/api/borrow-records/{borrow_id}/return", headers=r1).status_code == 403

    # 已下架图书被归还：库存照常 +1，但仍保持下架状态
    borrow_id2 = client.post("/api/borrow-records", headers=r1,
                             json={"book_id": 1}).json()["data"]["borrow_id"]
    assert client.delete("/api/books/1", headers=admin).status_code == 200  # 下架
    assert client.post(f"/api/borrow-records/{borrow_id2}/return", headers=admin).status_code == 200
    book = client.get("/api/books/1", headers=admin).json()["data"]
    assert book["status"] == "off_shelf"
    assert book["available_stock"] == 2


# ---------------------------------------------------------------- 5.5 续借

def test_renew_book_flow(client):
    r1 = reader1_headers(client)
    r2 = reader2_headers(client)
    admin = admin_headers(client)

    # 借阅 → 续借成功：应还日期在原应还日期上顺延 30 天，续借次数 +1，不新建记录
    borrow_id = client.post("/api/borrow-records", headers=r1,
                            json={"book_id": 1}).json()["data"]["borrow_id"]
    resp = client.post(f"/api/borrow-records/{borrow_id}/renew", headers=r1)
    assert resp.status_code == 200
    assert resp.json()["message"] == "续借成功"
    data = resp.json()["data"]
    assert data["borrow_id"] == borrow_id
    assert data["due_date"] == (TODAY + timedelta(days=60)).isoformat()
    assert data["renew_count"] == 1
    assert data["book_title"] == "计算机网络"

    # 每本书最多续借 1 次
    resp = client.post(f"/api/borrow-records/{borrow_id}/renew", headers=r1)
    assert resp.status_code == 400
    assert resp.json()["message"] == "已达到最多续借次数"

    # 不能续借别人的记录；管理员不能代续；不存在 404
    r2_borrow = client.post("/api/borrow-records", headers=r2,
                            json={"book_id": 2}).json()["data"]["borrow_id"]
    resp = client.post(f"/api/borrow-records/{r2_borrow}/renew", headers=r1)
    assert resp.status_code == 403
    assert resp.json()["message"] == "只能续借自己的借阅记录"
    assert client.post(f"/api/borrow-records/{r2_borrow}/renew", headers=admin).status_code == 403
    assert client.post("/api/borrow-records/999/renew", headers=r1).status_code == 404

    # 已归还的记录不能续借
    assert client.post(f"/api/borrow-records/{r2_borrow}/return", headers=admin).status_code == 200
    resp = client.post(f"/api/borrow-records/{r2_borrow}/renew", headers=r2)
    assert resp.status_code == 400
    assert resp.json()["message"] == "该借阅记录已归还，无法续借"

    # 已逾期的记录不能续借
    overdue_id = add_record(2, 2, TODAY - timedelta(days=31), TODAY - timedelta(days=1))
    resp = client.post(f"/api/borrow-records/{overdue_id}/renew", headers=r1)
    assert resp.status_code == 400
    assert resp.json()["message"] == "图书已逾期，无法续借"


# ---------------------------------------------------------------- 5.2 / 5.3 查询借阅记录

def test_my_borrows_and_admin_list(client):
    r1 = reader1_headers(client)
    admin = admin_headers(client)

    rec_a = client.post("/api/borrow-records", headers=r1,
                        json={"book_id": 1}).json()["data"]["borrow_id"]
    rec_b = client.post("/api/borrow-records", headers=r1,
                        json={"book_id": 2}).json()["data"]["borrow_id"]
    assert client.post(f"/api/borrow-records/{rec_b}/return", headers=admin).status_code == 200

    # 5.2 我的借阅记录：borrow_id 降序（新的在前）；读者视角不含读者信息字段
    data = client.get("/api/borrow-records/my", headers=r1).json()["data"]
    assert data["total"] == 2
    assert [item["borrow_id"] for item in data["items"]] == [rec_b, rec_a]
    assert set(data["items"][0].keys()) == {
        "borrow_id", "book_id", "book_title", "borrow_date", "due_date",
        "return_date", "status", "renew_count", "overdue_days",
    }
    assert data["items"][0]["status"] == "returned"
    assert data["items"][0]["return_date"] == TODAY.isoformat()
    assert data["items"][1]["return_date"] is None

    # status 筛选 + 分页
    assert client.get("/api/borrow-records/my?status=borrowing",
                      headers=r1).json()["data"]["total"] == 1
    assert client.get("/api/borrow-records/my?status=returned",
                      headers=r1).json()["data"]["total"] == 1
    assert client.get("/api/borrow-records/my?status=bad", headers=r1).status_code == 400
    page2 = client.get("/api/borrow-records/my?page=2&page_size=1", headers=r1).json()["data"]
    assert page2["total"] == 2 and page2["items"][0]["borrow_id"] == rec_a

    # 5.3 管理员查询全部：带读者信息；读者/图书/状态/关键词筛选
    data = client.get("/api/borrow-records", headers=admin).json()["data"]
    assert data["total"] == 2
    item = data["items"][0]
    assert item["user_id"] == 2 and item["username"] == "reader001" and item["real_name"] == "张三"
    assert item["book_title"] == "三体"
    assert client.get("/api/borrow-records?reader_id=2", headers=admin).json()["data"]["total"] == 2
    assert client.get("/api/borrow-records?book_id=1", headers=admin).json()["data"]["total"] == 1
    assert client.get("/api/borrow-records?status=borrowing",
                      headers=admin).json()["data"]["total"] == 1
    assert client.get("/api/borrow-records?keyword=三体", headers=admin).json()["data"]["total"] == 1
    assert client.get("/api/borrow-records?keyword=张三", headers=admin).json()["data"]["total"] == 2
    assert client.get("/api/borrow-records?status=bad", headers=admin).status_code == 400
    assert client.get("/api/borrow-records", headers=r1).status_code == 403  # 读者不能查全部

    # 逾期天数实时计算：再插一条 3 天前到期的未归还记录，我的借阅里 overdue_days = 3
    add_record(2, 2, TODAY - timedelta(days=33), TODAY - timedelta(days=6))
    items = client.get("/api/borrow-records/my?status=borrowing", headers=r1).json()["data"]["items"]
    assert any(item["overdue_days"] == 6 for item in items)


# ---------------------------------------------------------------- 6.1 / 6.2 逾期

def test_overdue_endpoints(client):
    r1 = reader1_headers(client)
    r2 = reader2_headers(client)
    admin = admin_headers(client)

    # 构造数据：reader001 逾期 5 天、reader002 逾期 2 天、未逾期的借阅、已归还的过期记录
    r1_overdue = add_record(2, 1, TODAY - timedelta(days=35), TODAY - timedelta(days=5))
    r2_overdue = add_record(3, 2, TODAY - timedelta(days=12), TODAY - timedelta(days=2))
    add_record(2, 1, TODAY - timedelta(days=3), TODAY + timedelta(days=27))  # 未逾期
    add_record(2, 2, TODAY - timedelta(days=20), TODAY - timedelta(days=4),
               status="returned", return_date=TODAY - timedelta(days=1))     # 已归还，不算逾期

    # 6.1 我的逾期记录（数组，due_date 升序）
    data = client.get("/api/overdue/my", headers=r1).json()["data"]
    assert len(data) == 1
    assert data[0] == {
        "borrow_id": r1_overdue, "book_id": 1, "book_title": "计算机网络",
        "borrow_date": (TODAY - timedelta(days=35)).isoformat(),
        "due_date": (TODAY - timedelta(days=5)).isoformat(),
        "overdue_days": 5,
    }
    data2 = client.get("/api/overdue/my", headers=r2).json()["data"]
    assert len(data2) == 1 and data2[0]["overdue_days"] == 2

    # 6.2 管理员逾期记录：逾期天数降序（due_date 升序），分页，关键词
    data = client.get("/api/overdue", headers=admin).json()["data"]
    assert data["total"] == 2
    assert [item["borrow_id"] for item in data["items"]] == [r1_overdue, r2_overdue]
    first = data["items"][0]
    assert first["user_id"] == 2 and first["username"] == "reader001" and first["real_name"] == "张三"
    assert first["overdue_days"] == 5
    assert client.get("/api/overdue?keyword=王五", headers=admin).json()["data"]["total"] == 1
    assert client.get("/api/overdue?keyword=三体", headers=admin).json()["data"]["total"] == 1
    assert client.get("/api/overdue?keyword=不存在", headers=admin).json()["data"]["total"] == 0
    page2 = client.get("/api/overdue?page=2&page_size=1", headers=admin).json()["data"]
    assert page2["total"] == 2 and page2["items"][0]["borrow_id"] == r2_overdue

    # 读者不能查全部逾期记录
    assert client.get("/api/overdue", headers=r1).status_code == 403
