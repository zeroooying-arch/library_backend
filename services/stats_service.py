"""
统计查询业务逻辑（C 负责，接口文档 8.1 ~ 8.4，MySQL 8 方言参数化 SQL）。

已实现功能：
- get_overview：首页统计（图书种类数 / 馆藏总册数 / 当前可借册数 / 当前借阅数 / 读者总数 / 逾期记录数）
- get_borrow_trend：借阅趋势（period=day/month，支持 start_date / end_date，无数据补 0）
- get_category_statistics：各分类的图书种类数与馆藏册数
- get_popular_books：热门图书排行（按历史借阅次数降序）

内部辅助：_month_start / _shift_month / _buckets（日期分桶）

说明：统计查询使用 SQLAlchemy text 执行参数化 SQL，不依赖 Book / Category / BorrowRecord ORM 类；
查询字段严格按 API 文档与五张表结构约定。
"""
from calendar import monthrange
from datetime import date, timedelta

from fastapi import HTTPException
from sqlalchemy import text
from sqlalchemy.orm import Session

from schemas.stats import (
    BorrowTrendItem,
    CategoryStatisticsItem,
    PopularBookItem,
    StatisticsOverview,
)


def get_overview(db: Session) -> StatisticsOverview:
    sql = text("""
        SELECT
            (SELECT COUNT(*) FROM books) AS book_count,
            (SELECT COALESCE(SUM(total_stock), 0) FROM books) AS total_stock,
            (SELECT COALESCE(SUM(available_stock), 0)
               FROM books WHERE status = 'active') AS available_stock,
            (SELECT COUNT(*) FROM borrow_records
              WHERE status = 'borrowing') AS current_borrows,
            (SELECT COUNT(*) FROM users
              WHERE role = 'reader') AS reader_count,
            (SELECT COUNT(*) FROM borrow_records
              WHERE status = 'borrowing' AND due_date < CURRENT_DATE()) AS overdue_count
    """)
    row = db.execute(sql).mappings().one()
    return StatisticsOverview(**{key: int(value or 0) for key, value in row.items()})


def _month_start(value: date) -> date:
    return value.replace(day=1)


def _shift_month(value: date, offset: int) -> date:
    month_index = value.year * 12 + (value.month - 1) + offset
    year, month_zero = divmod(month_index, 12)
    return date(year, month_zero + 1, 1)


def _buckets(start: date, end: date, period: str) -> list[date]:
    if period == "day":
        result = []
        current = start
        while current <= end:
            result.append(current)
            current += timedelta(days=1)
        return result
    result = []
    current = _month_start(start)
    last = _month_start(end)
    while current <= last:
        result.append(current)
        current = _shift_month(current, 1)
    return result


def get_borrow_trend(
    db: Session,
    period: str = "day",
    start_date: date | None = None,
    end_date: date | None = None,
) -> list[BorrowTrendItem]:
    if period not in ("day", "month"):
        raise HTTPException(status_code=400, detail="period 只能是 day 或 month")

    end = end_date or date.today()
    if start_date is not None:
        start = start_date
    elif period == "day":
        start = end - timedelta(days=29)
    else:
        start = _shift_month(_month_start(end), -11)

    if start > end:
        raise HTTPException(status_code=400, detail="start_date 不能晚于 end_date")

    fmt = "%Y-%m-%d" if period == "day" else "%Y-%m"
    borrow_sql = text("""
        SELECT DATE_FORMAT(borrow_date, :date_format) AS bucket, COUNT(*) AS amount
          FROM borrow_records
         WHERE DATE(borrow_date) BETWEEN :start_date AND :end_date
         GROUP BY bucket
    """)
    return_sql = text("""
        SELECT DATE_FORMAT(return_date, :date_format) AS bucket, COUNT(*) AS amount
          FROM borrow_records
         WHERE return_date IS NOT NULL
           AND DATE(return_date) BETWEEN :start_date AND :end_date
         GROUP BY bucket
    """)
    params = {"date_format": fmt, "start_date": start, "end_date": end}
    borrow_rows = db.execute(borrow_sql, params).mappings().all()
    return_rows = db.execute(return_sql, params).mappings().all()

    borrow_map = {row["bucket"]: int(row["amount"]) for row in borrow_rows}
    return_map = {row["bucket"]: int(row["amount"]) for row in return_rows}
    result = []
    for bucket_date in _buckets(start, end, period):
        key = bucket_date.strftime(fmt)
        result.append(BorrowTrendItem(
            date=key,
            borrow_count=borrow_map.get(key, 0),
            return_count=return_map.get(key, 0),
        ))
    return result


def get_category_statistics(db: Session) -> list[CategoryStatisticsItem]:
    sql = text("""
        SELECT
            c.category_id,
            c.category_name,
            COUNT(b.book_id) AS book_count,
            COALESCE(SUM(b.total_stock), 0) AS total_stock
          FROM categories AS c
          LEFT JOIN books AS b ON b.category_id = c.category_id
         GROUP BY c.category_id, c.category_name
         ORDER BY book_count DESC, c.category_id ASC
    """)
    rows = db.execute(sql).mappings().all()
    return [CategoryStatisticsItem(
        category_id=int(row["category_id"]),
        category_name=row["category_name"],
        book_count=int(row["book_count"] or 0),
        total_stock=int(row["total_stock"] or 0),
    ) for row in rows]


def get_popular_books(db: Session, limit: int = 10) -> list[PopularBookItem]:
    sql = text("""
        SELECT
            b.book_id,
            b.title,
            b.author,
            c.category_name,
            COUNT(br.borrow_id) AS borrow_count
          FROM books AS b
          LEFT JOIN categories AS c ON c.category_id = b.category_id
          LEFT JOIN borrow_records AS br ON br.book_id = b.book_id
         GROUP BY b.book_id, b.title, b.author, c.category_name
         ORDER BY borrow_count DESC, b.book_id ASC
         LIMIT :limit
    """)
    rows = db.execute(sql, {"limit": limit}).mappings().all()
    return [PopularBookItem(
        book_id=int(row["book_id"]),
        title=row["title"],
        author=row["author"],
        category_name=row["category_name"],
        borrow_count=int(row["borrow_count"] or 0),
    ) for row in rows]
