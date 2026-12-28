"""
图书分类路由（API 接口文档第三章）：

- GET    /api/categories               查询分类列表（所有已登录用户）
- POST   /api/categories               添加分类（管理员）
- PUT    /api/categories/{category_id} 修改分类（管理员）
- DELETE /api/categories/{category_id} 删除分类（管理员；分类下有图书时拒绝）
"""
from fastapi import APIRouter, Depends
from sqlalchemy.orm import Session

from database import get_db
from models.user import User
from schemas.category import CategoryCreate, CategoryOut, CategoryUpdate
from schemas.common import ApiResponse, ok
from services import category_service
from services.auth_service import get_current_user, require_admin

router = APIRouter(prefix="/api/categories", tags=["图书分类"])


@router.get("", summary="查询分类列表", response_model=ApiResponse[list[CategoryOut]])
def list_categories(
    current_user: User = Depends(get_current_user),
    db: Session = Depends(get_db),
):
    return ok(category_service.list_categories(db), "查询成功")


@router.post("", summary="添加分类", response_model=ApiResponse[CategoryOut])
def create_category(
    body: CategoryCreate,
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    return ok(category_service.create_category(db, body), "添加成功")


@router.put("/{category_id}", summary="修改分类", response_model=ApiResponse[CategoryOut])
def update_category(
    category_id: int,
    body: CategoryUpdate,
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    return ok(category_service.update_category(db, category_id, body), "修改成功")


@router.delete("/{category_id}", summary="删除分类", response_model=ApiResponse[None])
def delete_category(
    category_id: int,
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    category_service.delete_category(db, category_id)
    return ok(None, "删除成功")
