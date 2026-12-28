"""读者账户管理路由（第七部分）。"""
from fastapi import APIRouter, Depends, Query
from sqlalchemy.orm import Session

from database import get_db
from models.user import User
from schemas.common import ApiResponse, ok
from schemas.user import ReaderCreate, ReaderListPage, ReaderPasswordReset, ReaderStatusUpdate, ReaderUpdate, ReaderUserOut
from services import user_service
from services.auth_service import require_admin

router = APIRouter(prefix="/api/users/readers", tags=["读者账户管理"])


@router.get("", summary="查询读者列表", response_model=ApiResponse[ReaderListPage])
def list_readers(
    keyword: str | None = Query(default=None, max_length=100),
    reader_type_id: int | None = Query(default=None, gt=0),
    reader_type_code: str | None = Query(default=None, min_length=1, max_length=30),
    status: str | None = Query(default=None),
    page: int = Query(default=1, ge=1),
    page_size: int = Query(default=10, ge=1, le=100),
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    data = user_service.list_readers(
        db, keyword, reader_type_id, reader_type_code, status, page, page_size
    )
    return ok(data, "查询成功")


@router.get("/{user_id}", summary="查询读者详情", response_model=ApiResponse[ReaderUserOut])
def get_reader(
    user_id: int,
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    return ok(user_service.get_reader(db, user_id), "查询成功")


@router.post("", summary="添加读者", response_model=ApiResponse[ReaderUserOut])
def create_reader(
    body: ReaderCreate,
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    return ok(user_service.create_reader(db, body), "添加成功")


@router.put("/{user_id}", summary="修改读者信息", response_model=ApiResponse[ReaderUserOut])
def update_reader(
    user_id: int,
    body: ReaderUpdate,
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    return ok(user_service.update_reader(db, user_id, body), "修改成功")


@router.put("/{user_id}/status", summary="启用或禁用读者账户", response_model=ApiResponse[ReaderUserOut])
def update_reader_status(
    user_id: int,
    body: ReaderStatusUpdate,
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    return ok(user_service.update_reader_status(db, user_id, body.status), "状态修改成功")


@router.put("/{user_id}/reset-password", summary="重置读者密码", response_model=ApiResponse[None])
def reset_reader_password(
    user_id: int,
    body: ReaderPasswordReset,
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    user_service.reset_reader_password(db, user_id, body.new_password)
    return ok(None, "密码重置成功")
