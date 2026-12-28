"""
图书分类业务逻辑（接口文档 3.1 ~ 3.4）。

已实现功能：
- category_to_out：Category ORM → CategoryOut
- list_categories：查询全部分类（按 category_id 升序，不分页）
- create_category：添加分类（名称必填、非空、唯一）
- update_category：修改分类（部分更新；名称非空、唯一，可传 null 清空描述）
- delete_category：删除分类（分类下仍有图书时拒绝）

规则（已确认）：
- 分类名称必填、去首尾空格后非空、全局唯一（重复 → 400 "分类名称已存在"）；
- 分类下仍有图书（含已下架图书，它们仍属于该分类）时不能删除
  → 400 "该分类下仍有 N 本图书，无法删除"。
"""
from typing import Optional

from fastapi import HTTPException
from sqlalchemy import func, select
from sqlalchemy.exc import IntegrityError
from sqlalchemy.orm import Session

from models.book import Book
from models.category import Category
from schemas.category import CategoryCreate, CategoryOut, CategoryUpdate


def category_to_out(category: Category) -> CategoryOut:
    """把 Category ORM 对象转成接口输出对象。"""
    return CategoryOut(
        category_id=category.category_id,
        category_name=category.category_name,
        description=category.description,
        created_at=category.created_at.strftime("%Y-%m-%d %H:%M:%S") if category.created_at else None,
    )


def _get_category_or_404(db: Session, category_id: int) -> Category:
    category = db.get(Category, category_id)
    if category is None:
        raise HTTPException(status_code=404, detail="分类不存在")
    return category


def _check_name_available(db: Session, name: str, exclude_id: Optional[int] = None) -> None:
    """分类名称不能重复（修改时排除自己）。"""
    stmt = select(Category).where(Category.category_name == name)
    if exclude_id is not None:
        stmt = stmt.where(Category.category_id != exclude_id)
    if db.scalars(stmt).first() is not None:
        raise HTTPException(status_code=400, detail="分类名称已存在")


def list_categories(db: Session) -> list[CategoryOut]:
    """查询全部分类，按 category_id 升序（不分页）。"""
    categories = db.scalars(select(Category).order_by(Category.category_id.asc())).all()
    return [category_to_out(c) for c in categories]


def create_category(db: Session, payload: CategoryCreate) -> CategoryOut:
    """添加分类。"""
    name = payload.category_name.strip()
    if not name:
        raise HTTPException(status_code=400, detail="分类名称不能为空")
    _check_name_available(db, name)

    category = Category(category_name=name, description=payload.description)
    db.add(category)
    try:
        db.commit()
        db.refresh(category)
    except IntegrityError:
        # 并发创建同名分类时由数据库唯一索引兜底
        db.rollback()
        raise HTTPException(status_code=400, detail="分类名称已存在")
    return category_to_out(category)


def update_category(db: Session, category_id: int, payload: CategoryUpdate) -> CategoryOut:
    """修改分类（部分更新：只处理请求里实际出现的字段）。"""
    category = _get_category_or_404(db, category_id)
    fields = payload.model_fields_set

    if "category_name" in fields and payload.category_name is not None:
        name = payload.category_name.strip()
        if not name:
            raise HTTPException(status_code=400, detail="分类名称不能为空")
        _check_name_available(db, name, exclude_id=category_id)
        category.category_name = name

    if "description" in fields:
        # 显式传 null 表示清空分类描述
        category.description = payload.description

    try:
        db.commit()
    except IntegrityError:
        db.rollback()
        raise HTTPException(status_code=400, detail="分类名称已存在")
    db.refresh(category)
    return category_to_out(category)


def delete_category(db: Session, category_id: int) -> None:
    """删除分类：分类下仍有图书时不允许删除。"""
    category = _get_category_or_404(db, category_id)
    book_count = db.scalar(
        select(func.count()).select_from(Book).where(Book.category_id == category_id)
    ) or 0
    if book_count > 0:
        raise HTTPException(status_code=400, detail=f"该分类下仍有 {book_count} 本图书，无法删除")
    db.delete(category)
    db.commit()
