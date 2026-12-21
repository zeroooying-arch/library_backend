"""
认证模块路由（API 接口文档第二章）：

- POST /api/auth/login     用户登录
- GET  /api/auth/me        获取当前用户信息
- PUT  /api/auth/password  修改密码
"""
from fastapi import APIRouter, Depends
from sqlalchemy.orm import Session

from database import get_db
from models.user import User
from schemas.auth import ChangePasswordRequest, LoginRequest
from schemas.common import ok
from services import auth_service

router = APIRouter(prefix="/api/auth", tags=["认证"])


@router.post("/login", summary="用户登录")
def login(body: LoginRequest, db: Session = Depends(get_db)):
    data = auth_service.login(db, body.username, body.password)
    return ok(data, "登录成功")


@router.get("/me", summary="获取当前用户信息")
def get_me(current_user: User = Depends(auth_service.get_current_user)):
    return ok(auth_service.user_to_dict(current_user), "获取成功")


@router.put("/password", summary="修改密码")
def change_password(
    body: ChangePasswordRequest,
    current_user: User = Depends(auth_service.get_current_user),
    db: Session = Depends(get_db),
):
    auth_service.change_password(db, current_user, body.old_password, body.new_password)
    return ok(None, "密码修改成功")
