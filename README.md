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
│   ├── category.py         #   categories       （已实现）
│   ├── book.py             #   books            （已实现）
│   └── borrow_record.py    #   borrow_records   （已实现）
├── schemas/                # Pydantic 请求 / 响应数据结构
│   ├── common.py           #   统一响应 ApiResponse + ok()
│   ├── auth.py             #   登录、改密、UserOut、LoginData（已实现）
│   ├── reader_type.py      #   读者类型输出（已实现）
│   ├── category.py         #   分类请求/响应（已实现）
│   ├── user.py, stats.py   #   读者管理、统计（C，已实现）
│   ├── book.py             #   图书请求/响应（已实现）
│   └── borrow.py           #   借阅、归还、续借、逾期请求/响应（已实现）
├── routers/                # API 路由（按模块划分）
│   ├── auth.py             #   登录认证         （已实现）
│   ├── reader_types.py     #   读者类型查询     （已实现）
│   ├── categories.py       #   分类管理         （已实现）
│   ├── books.py            #   图书管理         （已实现）
│   ├── users.py            #   读者管理（C，已实现）
│   ├── borrow.py           #   借阅、归还、续借、逾期（已实现）
│   ├── reservation.py      #   预约（二期）
│   └── stats.py            #   统计（C，已实现）
├── services/               # 业务逻辑（每个文件开头列出已实现功能清单）
│   ├── auth_service.py     #   密码哈希、JWT、登录校验、鉴权依赖（已实现）
│   ├── reader_type_service.py  # 读者类型查询（已实现）
│   ├── category_service.py #   分类管理（已实现）
│   ├── book_service.py     #   图书管理、库存校验（已实现）
│   ├── user_service.py, stats_service.py  # 读者管理、统计（C，已实现）
│   └── borrow_service.py   #   借阅、归还、续借、逾期（已实现）
├── tests/
│   ├── conftest.py         # 测试统一用 SQLite（tests/test.db），强制禁止连 MySQL
│   ├── test_auth.py, test_app.py, test_users.py, test_categories.py, test_books.py,
│   ├── test_users_stats_schemas.py, test_borrow.py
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
| 第二阶段 | 项目基础 + 登录认证（2.1~2.3）+ 统一响应 Schema / 异常日志 | ✅ 已实现 |
| 第二阶段 | 读者类型查询（2.4） | ✅ 已实现 |
| 第三阶段 | 分类管理（3.1~3.4） | ✅ 已实现 |
| 第三阶段 | 图书管理（4.1~4.5） | ✅ 已实现 |
| 第三阶段 | 借阅、归还（5.1~5.4） | ✅ 已实现 |
| 第四阶段 | 续借、逾期（5.5、6.1~6.2） | ✅ 已实现 |
| 第四阶段 | 读者管理（7.x，C） | ✅ 已实现（test_users.py） |
| 第四阶段 | 统计（8.x，C） | ✅ 已实现；需在 MySQL 环境联调 |
| 二期 | 预约模块（P2，待 C 新增 reservations 表） | 暂缓 |

> 测试：`pytest tests/ -v` 共 40 项（test_auth 12 + test_app 4 + test_users 2 + test_categories 6 + test_books 5 + test_users_stats_schemas 3 + test_borrow 8），统一跑在 SQLite（tests/test.db）上。


## C 部分（第七、八部分）实现说明

- 第七部分：读者列表/详情/新增/修改/启停用/重置密码，复用 `get_db()`、`require_admin`、`ok()` 和 `auth_service.hash_password()`。
- 第八部分：总览、借阅趋势、分类统计、热门图书排行。统计查询使用 SQLAlchemy 参数化 SQL，面向 MySQL 8；这是因为当前压缩包中的 `models/book.py`、`models/category.py`、`models/borrow_record.py` 仍为占位文件。
- `main.py` 已注册 `users.router` 与 `stats.router`。
- 本次未实现第 2.4 节读者类型查询接口，也未改动 B 负责的图书、分类、借阅业务模块。
- 安装依赖后可运行 `pytest tests/ -v`；统计接口还需要在已执行五张业务表建表 SQL 的 MySQL 数据库中进行联调。
