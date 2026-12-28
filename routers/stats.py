"""统计信息路由（第八部分）。"""
from datetime import date

from fastapi import APIRouter, Depends, Query
from sqlalchemy.orm import Session

from database import get_db
from models.user import User
from schemas.common import ApiResponse, ok
from schemas.stats import (
    BorrowTrendItem,
    CategoryStatisticsItem,
    PopularBookItem,
    StatisticsOverview,
)
from services import stats_service
from services.auth_service import require_admin

router = APIRouter(prefix="/api/statistics", tags=["统计信息"])


@router.get("/overview", summary="获取首页统计数据", response_model=ApiResponse[StatisticsOverview])
def get_overview(
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    return ok(stats_service.get_overview(db), "获取成功")


@router.get("/borrow-trend", summary="获取借阅趋势", response_model=ApiResponse[list[BorrowTrendItem]])
def get_borrow_trend(
    period: str = Query(default="day"),
    start_date: date | None = Query(default=None),
    end_date: date | None = Query(default=None),
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    data = stats_service.get_borrow_trend(db, period, start_date, end_date)
    return ok(data, "获取成功")


@router.get("/category", summary="获取分类统计", response_model=ApiResponse[list[CategoryStatisticsItem]])
def get_category_statistics(
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    return ok(stats_service.get_category_statistics(db), "获取成功")


@router.get("/popular-books", summary="获取热门图书排行", response_model=ApiResponse[list[PopularBookItem]])
def get_popular_books(
    limit: int = Query(default=10, ge=1, le=50),
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    return ok(stats_service.get_popular_books(db, limit), "获取成功")
