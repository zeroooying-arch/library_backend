# library_backend — 图书管理系统 FastAPI 后端

基于 Qt 6 + FastAPI + MySQL 的课程项目后端（负责人：B，读者管理与统计模块由 C 实现后集成）。

## 目录结构

```
library_backend/
├── main.py                 # FastAPI 入口：统一异常处理、注册路由、/api/health
├── config.py               # 配置：数据库连接串、JWT 密钥与有效期（读 .env）
├── database.py             # 数据库连接：engine / SessionLocal / Base / get_db
├── .env.example            # 环境变量示例（复制为 .env 后填写）
├── models/                 # SQLAlchemy 模型，对应 C 设计的 5 张表
│   ├── user.py             #   users            （已实现）
│   ├── reader_type.py      #   reader_types     （已实现）
│   ├── category.py         #   categories       （待实现）
│   ├── book.py             #   books            （待实现）
│   └── borrow_record.py    #   borrow_records   （待实现）
├── schemas/                # Pydantic 请求 / 响应数据结构
│   ├── common.py           #   统一响应 ok()
│   └── auth.py             #   登录、改密、UserOut（已实现）
├── routers/                # API 路由（按模块划分）
│   ├── auth.py             #   登录认证         （已实现）
│   ├── books.py            #   图书管理（待实现）
│   ├── categories.py       #   分类管理（待实现）
│   ├── users.py            #   读者类型+读者管理（C，待实现）
│   ├── borrow.py           #   借阅、归还、续借、逾期（待实现）
│   ├── reservation.py      #   预约（二期）
│   └── stats.py            #   统计（C，待实现）
├── services/               # 业务逻辑
│   └── auth_service.py     #   密码哈希、JWT、登录校验、鉴权依赖（已实现）
├── tests/
│   └── test_auth.py        # 登录认证冒烟测试（SQLite，不依赖 MySQL）
├── docs/
│   └── API接口文档.md      # 接口文档 V2.1（B 维护，A、C 对照开发）
└── requirements.txt        # 依赖
```

## 快速开始

```bash
# 1. 创建虚拟环境并安装依赖（建议在 library_backend 目录下）
python -m venv .venv
.venv\Scripts\activate          # Windows；macOS/Linux 用 source .venv/bin/activate
pip install -r requirements.txt

# 2. 配置数据库：复制 .env.example 为 .env，填自己的 MySQL 密码
#    （数据库和 5 张表由 C 的建表 SQL + 初始化 SQL 创建）
#    DATABASE_URL 和 JWT_SECRET_KEY 是必填项（无默认值），不配置启动会直接报错；
#    JWT 密钥按 .env.example 里的命令生成随机字符串填入

# 3. 启动服务
uvicorn main:app --reload
#    Swagger 文档：http://127.0.0.1:8000/docs
#    健康检查：    http://127.0.0.1:8000/api/health

# 4. 跑冒烟测试
#    .env 里配了 TEST_DATABASE_URL（library_test 库）→ 测试走 MySQL 测试库（需先建库：
#      CREATE DATABASE library_test CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;）
#    没配 TEST_DATABASE_URL → 自动退回 SQLite 文件库（Python 自带，无需安装）
#    注意：测试库名必须以 _test 结尾，否则拒绝运行（防止误删正式库数据）
pytest tests/ -v
```

## 当前进度

| 阶段 | 内容 | 状态 |
|---|---|---|
| 第二阶段 | 项目基础（配置、数据库连接、统一响应/异常）+ 登录认证（2.1~2.3） | ✅ 已实现，10 项测试通过 |
| 第二阶段 | 读者类型查询（2.4） | 待实现 |
| 第三阶段 | 分类、图书、借阅、归还 | 待实现 |
| 第四阶段 | 续借、逾期、读者管理（C）、统计（C） | 待实现 |
| 二期 | 预约模块（P2，待 C 新增 reservations 表） | 暂缓 |
