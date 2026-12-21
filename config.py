"""
项目配置。

所有配置都通过环境变量读取（也可以在 library_backend 目录放一个 .env 文件，
pydantic-settings 会自动加载；.env 已在 .gitignore 中，不会提交到仓库）。

环境变量：
- DATABASE_URL        MySQL 连接串，格式：
                      mysql+pymysql://用户名:密码@主机:端口/库名?charset=utf8mb4
- JWT_SECRET_KEY      JWT 签名密钥，上线前务必换成随机字符串
- JWT_EXPIRE_MINUTES  Token 有效期（分钟），默认 1440 = 24 小时（见接口文档 1.7）
"""
from pydantic_settings import BaseSettings, SettingsConfigDict


class Settings(BaseSettings):
    model_config = SettingsConfigDict(
        env_file=".env",
        env_file_encoding="utf-8",
        extra="ignore",  # .env 里有多余变量时不报错
    )

    DATABASE_URL: str = "mysql+pymysql://root:123456@127.0.0.1:3306/library?charset=utf8mb4"
    JWT_SECRET_KEY: str = "dev-secret-key-change-me"
    JWT_ALGORITHM: str = "HS256"
    JWT_EXPIRE_MINUTES: int = 60 * 24  # 24 小时


settings = Settings()
