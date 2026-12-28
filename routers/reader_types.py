"""
读者类型查询路由（API 接口文档 2.4）：

- GET /api/reader-types  查询三种读者类型的借阅规则（所有已登录用户）
"""
from fastapi import APIRouter, Depends
from sqlalchemy.orm import Session

from database import get_db
from models.user import User
from schemas.common import ApiResponse, ok
from schemas.reader_type import ReaderTypeOut
from services import reader_type_service
from services.auth_service import get_current_user

router = APIRouter(prefix="/api/reader-types", tags=["读者类型"])


@router.get("", summary="查询读者类型规则", response_model=ApiResponse[list[ReaderTypeOut]])
def list_reader_types(
    current_user: User = Depends(get_current_user),
    db: Session = Depends(get_db),
):
    return ok(reader_type_service.list_reader_types(db), "查询成功")
