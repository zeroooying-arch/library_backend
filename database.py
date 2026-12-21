"""
数据库连接。

- engine：SQLAlchemy 引擎，连接 C 创建的 MySQL 数据库（库名 library）
- SessionLocal：会话工厂，每个请求创建一个数据库会话
- Base：ORM 模型基类（models/ 下的表都继承它）
- get_db()：FastAPI 依赖，请求进来时打开会话，请求结束自动关闭

注意：MySQL 的实际表由 C 的建表 SQL 创建，这里只负责连接和会话管理。
"""
from sqlalchemy import create_engine
from sqlalchemy.orm import DeclarativeBase, sessionmaker

from config import settings


class Base(DeclarativeBase):
    """所有 ORM 模型的基类。"""


# SQLite 只用于本地冒烟测试（pytest 用临时文件库），它要求 check_same_thread=False；MySQL 不需要
connect_args = {"check_same_thread": False} if settings.DATABASE_URL.startswith("sqlite") else {}

engine = create_engine(
    settings.DATABASE_URL,
    pool_pre_ping=True,  # 取连接前先 ping 一下，避免 MySQL 空闲断开后第一次请求报错
    pool_recycle=3600,   # 一条连接最多复用 1 小时
    connect_args=connect_args,
)

SessionLocal = sessionmaker(bind=engine, autoflush=False, autocommit=False)


def get_db():
    """每个请求一个独立的数据库会话，用完自动关闭。"""
    db = SessionLocal()
    try:
        yield db
    finally:
        db.close()
