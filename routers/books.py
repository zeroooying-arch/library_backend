"""
图书管理路由（API 接口文档第四章）。

已实现接口：
- GET    /api/books               查询图书列表（已登录；关键词/分类/状态筛选 + 分页）
- GET    /api/books/{book_id}     查询图书详情（已登录；读者不可见已下架图书）
- POST   /api/books               添加图书（管理员）
- PUT    /api/books/{book_id}     修改图书（管理员；库存按"总库存-已借出"重算可借库存）
- DELETE /api/books/{book_id}     下架图书（管理员；软删除 status=off_shelf）
"""
from typing import Optional

from fastapi import APIRouter, Depends, Query
from sqlalchemy.orm import Session

from database import get_db
from models.user import User
from schemas.book import BookCreate, BookDetailOut, BookListPage, BookUpdate
from schemas.common import ApiResponse, ok
from services import book_service
from services.auth_service import get_current_user, require_admin

router = APIRouter(prefix="/api/books", tags=["图书管理"])


@router.get("", summary="查询图书列表", response_model=ApiResponse[BookListPage])
def list_books(
    keyword: Optional[str] = Query(default=None, max_length=100),
    category_id: Optional[int] = Query(default=None, gt=0),
    status: Optional[str] = Query(default=None),
    page: int = Query(default=1, ge=1),
    page_size: int = Query(default=10, ge=1, le=100),
    current_user: User = Depends(get_current_user),
    db: Session = Depends(get_db),
):
    data = book_service.list_books(
        db,
        keyword=keyword,
        category_id=category_id,
        status=status,
        page=page,
        page_size=page_size,
        is_admin=(current_user.role == "admin"),
    )
    return ok(data, "查询成功")


@router.get("/{book_id}", summary="查询图书详情", response_model=ApiResponse[BookDetailOut])
def get_book(
    book_id: int,
    current_user: User = Depends(get_current_user),
    db: Session = Depends(get_db),
):
    data = book_service.get_book(db, book_id, is_admin=(current_user.role == "admin"))
    return ok(data, "查询成功")


@router.post("", summary="添加图书", response_model=ApiResponse[BookDetailOut])
def create_book(
    body: BookCreate,
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    return ok(book_service.create_book(db, body), "添加成功")


@router.put("/{book_id}", summary="修改图书信息", response_model=ApiResponse[BookDetailOut])
def update_book(
    book_id: int,
    body: BookUpdate,
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    return ok(book_service.update_book(db, book_id, body), "修改成功")


@router.delete("/{book_id}", summary="下架图书", response_model=ApiResponse[None])
def delete_book(
    book_id: int,
    admin: User = Depends(require_admin),
    db: Session = Depends(get_db),
):
    book_service.delete_book(db, book_id)
    return ok(None, "下架成功")
