"""
认证业务逻辑。

已实现功能：
- hash_password / verify_password：bcrypt 密码哈希与校验（文档 1.7）
- create_access_token / decode_access_token：JWT 生成与解析（HS256，24 小时有效）
- user_to_out：User ORM → UserOut（含读者类型及借阅规则字段 max_borrow_count / loan_days / max_renew_count）
- login：登录校验（账号密码、停用检查），返回 LoginData（文档 2.1）
- change_password：修改密码（验证原密码、新旧不能相同，文档 2.3）
- get_current_user：FastAPI 鉴权依赖（解析 Authorization: Bearer <token>；无效 401、停用 403）
- require_admin：FastAPI 鉴权依赖（要求管理员角色，否则 403）

出错时统一 raise HTTPException(状态码, 提示语)，
由 main.py 的全局异常处理器包装成 {"code": ..., "message": ..., "data": null}。
"""
from datetime import datetime, timedelta, timezone
from typing import Optional

import bcrypt
from fastapi import Depends, HTTPException
from fastapi.security import HTTPAuthorizationCredentials, HTTPBearer
from jose import JWTError, jwt
from sqlalchemy import select
from sqlalchemy.orm import Session

from config import settings
from database import get_db
from models.user import User
from schemas.auth import LoginData, UserOut


# ---------------------------------------------------------------- 密码哈希

def hash_password(plain: str) -> str:
    """把明文密码变成 bcrypt 哈希（入库前调用）。"""
    # bcrypt 只处理前 72 字节，这里先截断，避免超长密码直接报错
    return bcrypt.hashpw(plain.encode("utf-8")[:72], bcrypt.gensalt()).decode("utf-8")


def verify_password(plain: str, password_hash: str) -> bool:
    """校验明文密码与数据库里的哈希是否匹配。"""
    try:
        return bcrypt.checkpw(plain.encode("utf-8")[:72], password_hash.encode("utf-8"))
    except ValueError:
        return False  # 数据库里的哈希格式异常时视为不匹配


# ---------------------------------------------------------------- JWT

def create_access_token(user: User) -> str:
    """登录成功后生成 Token：sub = 用户 ID，role = 角色，exp = 过期时间。"""
    expire = datetime.now(timezone.utc) + timedelta(minutes=settings.JWT_EXPIRE_MINUTES)
    payload = {"sub": str(user.user_id), "role": user.role, "exp": expire}
    return jwt.encode(payload, settings.JWT_SECRET_KEY, algorithm=settings.JWT_ALGORITHM)


def decode_access_token(token: str) -> dict:
    """解析 Token；签名不对、过期、格式错都统一抛 401。"""
    try:
        return jwt.decode(token, settings.JWT_SECRET_KEY, algorithms=[settings.JWT_ALGORITHM])
    except JWTError:
        raise HTTPException(status_code=401, detail="未登录或登录已过期")


# ---------------------------------------------------------------- 用户输出

def user_to_out(user: User) -> UserOut:
    """把 User ORM 对象转成接口用的 UserOut（字段定义只在 schemas/auth.py 一处维护）。"""
    reader_type = user.reader_type  # 管理员为 None
    return UserOut(
        user_id=user.user_id,
        username=user.username,
        real_name=user.real_name,
        role=user.role,
        reader_type_id=user.reader_type_id,
        reader_type_code=reader_type.type_code if reader_type else None,
        reader_type_name=reader_type.type_name if reader_type else None,
        max_borrow_count=reader_type.max_borrow_count if reader_type else None,
        loan_days=reader_type.loan_days if reader_type else None,
        max_renew_count=reader_type.max_renew_count if reader_type else None,
        phone=user.phone,
        email=user.email,
        status=user.status,
        # 数据库里 created_at 按模型声明非空；万一为空也保持原有行为返回 null（字段已声明 Optional）
        created_at=user.created_at.strftime("%Y-%m-%d %H:%M:%S") if user.created_at else None,
    )


# ---------------------------------------------------------------- 登录 / 改密

def login(db: Session, username: str, password: str) -> LoginData:
    """校验账号密码，成功返回 LoginData（含 token、token_type、expires_in、user）。"""
    user = db.scalars(select(User).where(User.username == username)).first()
    # 账号不存在和密码错误用同一句提示，避免暴露"账号是否存在"
    if user is None or not verify_password(password, user.password_hash):
        raise HTTPException(status_code=400, detail="账号或密码错误")
    if user.status != "active":
        raise HTTPException(status_code=403, detail="账号已被停用，请联系管理员")
    return LoginData(
        token=create_access_token(user),
        token_type="Bearer",
        expires_in=settings.JWT_EXPIRE_MINUTES * 60,
        user=user_to_out(user),
    )


def change_password(db: Session, user: User, old_password: str, new_password: str) -> None:
    """修改当前登录用户的密码（文档 2.3）。"""
    if not verify_password(old_password, user.password_hash):
        raise HTTPException(status_code=400, detail="原密码错误")
    if new_password == old_password:
        raise HTTPException(status_code=400, detail="新密码不能与原密码相同")
    user.password_hash = hash_password(new_password)
    db.commit()


# ---------------------------------------------------------------- 鉴权依赖

# auto_error=False：没带 Token 时不自动报错，由下面自己抛统一格式的 401
bearer_scheme = HTTPBearer(auto_error=False)


def get_current_user(
    credentials: Optional[HTTPAuthorizationCredentials] = Depends(bearer_scheme),
    db: Session = Depends(get_db),
) -> User:
    """
    FastAPI 依赖：从请求头 Authorization: Bearer <token> 解析出当前登录用户。
    其他需要登录的接口写 current_user: User = Depends(get_current_user) 即可。
    """
    if credentials is None:
        raise HTTPException(status_code=401, detail="未登录或登录已过期")
    payload = decode_access_token(credentials.credentials)
    try:
        user_id = int(payload.get("sub", ""))
    except (TypeError, ValueError):
        raise HTTPException(status_code=401, detail="未登录或登录已过期")
    user = db.get(User, user_id)
    if user is None:
        raise HTTPException(status_code=401, detail="未登录或登录已过期")
    if user.status != "active":
        raise HTTPException(status_code=403, detail="账号已被停用，请联系管理员")
    return user


def require_admin(current_user: User = Depends(get_current_user)) -> User:
    """FastAPI 依赖：要求当前用户是管理员，否则 403。"""
    if current_user.role != "admin":
        raise HTTPException(status_code=403, detail="当前用户没有操作权限")
    return current_user
