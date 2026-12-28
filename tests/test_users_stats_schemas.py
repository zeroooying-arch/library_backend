"""
C 模块（读者管理 7.x、统计 8.x）响应 Schema 改造后的校验测试：

- 读者管理接口现在挂了 response_model，但输出字段与改造前完全一致（C 版 UserOut 的 11 个字段）；
- 统计 service 返回 Pydantic 模型（用假 db 验证"行 → 模型"的转换，不依赖 MySQL；
  真实 SQL 是 MySQL 方言，仍需在 MySQL 环境联调）；
- OpenAPI 中能查到统一响应 Schema。
"""
import pytest
from datetime import date

from fastapi.testclient import TestClient

from database import Base, SessionLocal, engine
import models  # noqa: F401  导入后所有模型才会注册到 Base
from main import app
from models.reader_type import ReaderType
from models.user import User
from schemas.stats import (
    BorrowTrendItem,
    CategoryStatisticsItem,
    PopularBookItem,
    StatisticsOverview,
)
from services import stats_service
from services.auth_service import hash_password

# 改造前读者管理接口 user 对象的字段集合（C 版 UserOut），输出必须零变化
EXPECTED_USER_KEYS = {
    "user_id", "username", "real_name", "role", "reader_type_id",
    "reader_type_code", "reader_type_name", "phone", "email", "status", "created_at",
}


@pytest.fixture()
def client():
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
    ])
    db.commit()
    db.close()
    yield TestClient(app)


def admin_headers(client):
    token = client.post("/api/auth/login",
                        json={"username": "admin", "password": "admin123"}).json()["data"]["token"]
    return {"Authorization": f"Bearer {token}"}


def test_users_endpoints_output_fields_unchanged(client):
    """读者管理接口输出仍是 C 版 UserOut 的 11 个字段：不多不少（保留 C 版本）。"""
    headers = admin_headers(client)

    resp = client.get("/api/users/readers", headers=headers)
    page = resp.json()["data"]
    assert set(page.keys()) == {"total", "page", "page_size", "items"}
    assert set(page["items"][0].keys()) == EXPECTED_USER_KEYS

    resp = client.get("/api/users/readers/2", headers=headers)
    assert set(resp.json()["data"].keys()) == EXPECTED_USER_KEYS

    resp = client.post("/api/users/readers", headers=headers, json={
        "username": "reader002", "password": "123456",
        "real_name": "李四", "reader_type_code": "undergraduate"})
    assert set(resp.json()["data"].keys()) == EXPECTED_USER_KEYS

    resp = client.put("/api/users/readers/2", headers=headers, json={"phone": "13900000000"})
    assert set(resp.json()["data"].keys()) == EXPECTED_USER_KEYS

    resp = client.put("/api/users/readers/2/status", headers=headers, json={"status": "disabled"})
    assert set(resp.json()["data"].keys()) == EXPECTED_USER_KEYS


def test_openapi_has_users_and_stats_response_schemas():
    client = TestClient(app)
    spec = client.get("/openapi.json").json()
    schemas = spec["components"]["schemas"]
    for name in ("ReaderListPage", "StatisticsOverview", "BorrowTrendItem",
                 "CategoryStatisticsItem", "PopularBookItem"):
        assert name in schemas, f"OpenAPI 缺少 Schema: {name}"
    for path in ("/api/users/readers", "/api/statistics/overview",
                 "/api/statistics/borrow-trend", "/api/statistics/category",
                 "/api/statistics/popular-books"):
        ref = str(spec["paths"][path]["get"]["responses"]["200"]["content"]["application/json"]["schema"])
        assert "ApiResponse" in ref, f"{path} 没有挂统一响应 response_model"


# ---------------- 统计 service：用假 db 验证 行 → 模型 转换（真实 SQL 需 MySQL 联调）

class _FakeMappings:
    def __init__(self, rows):
        self._rows = rows

    def one(self):
        return self._rows[0]

    def all(self):
        return self._rows


class _FakeResult:
    def __init__(self, rows):
        self._rows = rows

    def mappings(self):
        return _FakeMappings(self._rows)


class _FakeDB:
    """按调用顺序依次返回预设结果集，模拟 Session.execute。"""

    def __init__(self, *result_rows):
        self._queue = list(result_rows)

    def execute(self, sql, params=None):
        return _FakeResult(self._queue.pop(0))


def test_stats_service_returns_schema_models():
    db = _FakeDB([{
        "book_count": 120, "total_stock": 1000, "available_stock": 800,
        "current_borrows": 200, "reader_count": None, "overdue_count": 12,
    }])
    overview = stats_service.get_overview(db)
    assert isinstance(overview, StatisticsOverview)
    assert overview.book_count == 120
    assert overview.reader_count == 0  # None → 0，与原 dict 版本行为一致

    db = _FakeDB(
        [{"bucket": "2026-12-01", "amount": 5}],
        [{"bucket": "2026-12-02", "amount": 2}],
    )
    trend = stats_service.get_borrow_trend(db, "day", date(2026, 12, 1), date(2026, 12, 2))
    assert all(isinstance(item, BorrowTrendItem) for item in trend)
    assert trend == [
        BorrowTrendItem(date="2026-12-01", borrow_count=5, return_count=0),
        BorrowTrendItem(date="2026-12-02", borrow_count=0, return_count=2),
    ]

    db = _FakeDB([{"category_id": 1, "category_name": "计算机", "book_count": 2, "total_stock": 8}])
    cats = stats_service.get_category_statistics(db)
    assert isinstance(cats[0], CategoryStatisticsItem)
    assert cats[0].total_stock == 8

    db = _FakeDB([
        {"book_id": 1, "title": "计算机网络", "author": "谢希仁",
         "category_name": "计算机", "borrow_count": 25},
        {"book_id": 2, "title": "无分类书", "author": "某作者",
         "category_name": None, "borrow_count": None},
    ])
    books = stats_service.get_popular_books(db, limit=5)
    assert all(isinstance(item, PopularBookItem) for item in books)
    assert books[0].borrow_count == 25
    assert books[1].category_name is None and books[1].borrow_count == 0
