"""
借阅 / 归还 / 续借 / 逾期路由（API 接口文档第五、六章）。

已实现接口：
- POST /api/borrow-records                       借阅图书（读者）
- GET  /api/borrow-records/my                    查询我的借阅记录（读者本人）
- GET  /api/borrow-records                       管理员查询全部借阅记录
- POST /api/borrow-records/{borrow_id}/return    归还确认（管理员）
- POST /api/borrow-records/{borrow_id}/renew     续借图书（读者本人）
- GET  /api/overdue/my                           查询我的逾期记录（读者本人）
- GET  /api/overdue                              管理员查询所有逾期记录
"""
from typing import Optional

from fastapi import APIRouter, Depends, Query
from sqlalchemy.orm import Session

from database import get_db
from models.user import User
from schemas.borrow import (
    BorrowCreate,
    BorrowRecordAdminOut,
    BorrowRecordAdminPage,
    BorrowRecordPage,
    BorrowResult,
    OverdueAdminPage,
    OverdueItem,
    RenewResult,
)
from schemas.common import ApiResponse, ok
from services import borrow_service
from services.auth_service import get_current_user, require_admin

router = APIRouter(prefix="/api/borrow-records", tags=["借阅管理"])
overdue_router = APIRouter(prefix="/api/overdue", tags=["逾期管理"])


@router.post("", summary="借阅图书", response_model=ApiResponse[BorrowResult])
def borrow_book(
    body: BorrowCreate,
    current_user: User = Depends(get_current_user),
    db: Session = Depends(get_db),
):
    data = borrow_service.borrow_book(db, current_user, body)
    return ok(data, "借阅成功")


@router.get("/my", summary="查询我的借阅记录", response_model=ApiResponse[BorrowRecordPage])
def my_borrows(
    status: Optional[str] = Query(default=None),
    page: int = Query(default=1, ge=1),
    page_size: int = Query(default=10, ge=1, le=100),
    current_user: User = Depends(get_current_user),
    db: Session = Depends(get_db),
):
    data = borrow_service.list_my_borrows(db, current_user, status, page, page_size)
    return ok(data, "查询成功")


@router.get("", summary="管理员查询全部借阅记录", response_model=ApiResponse[BorrowRecordAdminPage])
def all_borrows(
    reader_id: Optional[int] = Query(default=None, gt=0),
    book_id: Optional[int] = Query(default=None, gt=0),
    status: Optional[str] = Query(default=None),
    keyword: Optional[str] = Query(default=None, max_length=100),
    page: int = Query(default=1, ge=1),
    page_size: int = Query(default=10, ge=1, le=100),
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    data = borrow_service.list_all_borrows(db, reader_id, book_id, status, keyword, page, page_size)
    return ok(data, "查询成功")


@router.post("/{borrow_id}/return", summary="管理员归还图书", response_model=ApiResponse[BorrowRecordAdminOut])
def return_book(
    borrow_id: int,
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    data = borrow_service.return_book(db, borrow_id)
    return ok(data, "归还成功")


@router.post("/{borrow_id}/renew", summary="续借图书", response_model=ApiResponse[RenewResult])
def renew_book(
    borrow_id: int,
    current_user: User = Depends(get_current_user),
    db: Session = Depends(get_db),
):
    data = borrow_service.renew_book(db, current_user, borrow_id)
    return ok(data, "续借成功")


@overdue_router.get("/my", summary="查询我的逾期记录", response_model=ApiResponse[list[OverdueItem]])
def my_overdue(
    current_user: User = Depends(get_current_user),
    db: Session = Depends(get_db),
):
    return ok(borrow_service.list_my_overdue(db, current_user), "查询成功")


@overdue_router.get("", summary="管理员查询所有逾期记录", response_model=ApiResponse[OverdueAdminPage])
def all_overdue(
    keyword: Optional[str] = Query(default=None, max_length=100),
    page: int = Query(default=1, ge=1),
    page_size: int = Query(default=10, ge=1, le=100),
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    return ok(borrow_service.list_all_overdue(db, keyword, page, page_size), "查询成功")
