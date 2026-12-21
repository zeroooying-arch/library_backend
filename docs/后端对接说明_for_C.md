# 后端对接说明（回复 C 的问题）

> 整理：B ｜ 日期：2026-12-21 ｜ 依据：`library_backend/` 现有代码 + `docs/API接口文档.md` V2.1

## 1. 仓库地址和目录结构

- **远程仓库：尚未创建**（建好后会把 Gitee / GitHub 地址发群里）。目前完整代码在 B 的电脑 `D:\library_backend`。
- **实际目录结构**（`routers/`、`schemas/`、`services/` 就是这些名字，没有改名）：

```text
library_backend/
├── main.py                 # FastAPI 入口：全局异常处理、路由注册、/api/health
├── config.py               # 配置：读 .env（DATABASE_URL / JWT_SECRET_KEY / JWT_EXPIRE_MINUTES）
├── database.py             # engine / SessionLocal / Base / get_db()
├── .env.example            # 环境变量示例（复制为 .env 填 MySQL 密码）
├── requirements.txt        # 依赖清单
├── docs/
│   ├── API接口文档.md       # 接口文档 V2.1（唯一开发依据）
│   └── 后端对接说明_for_C.md # 本文档
├── models/                 # 已实现：user.py(users)、reader_type.py(reader_types)
│   ├── category.py         #   categories      （占位，待实现）
│   ├── book.py             #   books           （占位，待实现）
│   └── borrow_record.py    #   borrow_records  （占位，待实现）
├── schemas/                # 已实现：common.py（ok 响应）、auth.py
│   ├── user.py             #   读者管理请求/响应结构（占位，C 用）
│   └── stats.py            #   统计响应结构（占位，C 用）
├── routers/                # 已实现：auth.py
│   ├── users.py            #   读者类型查询 + 读者管理（占位，C 用）
│   └── stats.py            #   统计接口（占位，C 用）
├── services/               # 已实现：auth_service.py
│   ├── user_service.py     #   读者管理业务逻辑（占位，C 用）
│   └── stats_service.py    #   统计业务逻辑（占位，C 用）
└── tests/
    └── test_auth.py        # 登录认证冒烟测试（10 项，已通过）
```

- C 的开发位置：`routers/users.py`、`routers/stats.py`、`services/user_service.py`、`services/stats_service.py`、`schemas/user.py`、`schemas/stats.py`。
- 新路由写好后要在 `main.py` 里 `app.include_router(...)` 注册（和 `auth.router` 一样）。

## 2. database.py 是 get_db() 依赖

- `database.py` 提供：`engine`、`SessionLocal`、`Base`（ORM 模型基类）、**`get_db()`**（FastAPI 依赖，yield 一个 SQLAlchemy Session，请求结束自动关闭）。**没有 get_connection()**。
- 用法（和普通 FastAPI 项目一样）：

```python
from fastapi import Depends
from sqlalchemy.orm import Session
from database import get_db

@router.get("/api/users/readers")
def list_readers(db: Session = Depends(get_db)):
    ...
```

- 连接串在 `config.py` 的 `settings.DATABASE_URL`（环境变量 / `.env`，格式 `mysql+pymysql://用户:密码@127.0.0.1:3306/library?charset=utf8mb4`）。C 不需要自己建连接。

## 3. 统一响应工具

- **成功**：`schemas/common.py` 里的 `ok(data=None, message="操作成功")`，返回 `{"code": 200, "message": message, "data": data}`：

```python
from schemas.common import ok

return ok(data, "查询成功")
```

- **失败：没有 error() 函数**。业务错误一律 `raise HTTPException(status_code=..., detail="提示语")`，由 `main.py` 的全局异常处理器统一包装成 `{"code": 状态码, "message": detail, "data": None}`：

```python
from fastapi import HTTPException

raise HTTPException(status_code=400, detail="分类名称已存在")
raise HTTPException(status_code=404, detail="读者不存在")
```

- 约定：`code` 与 HTTP 状态码一致（200/400/401/403/404/422/500，见接口文档 1.5）；`detail` 就是给前端展示的 message。

## 4. 认证依赖的 import 路径和用法

两个依赖都在 `services/auth_service.py`：

```python
from fastapi import Depends
from sqlalchemy.orm import Session
from database import get_db
from models.user import User
from services.auth_service import get_current_user, require_admin

# 仅管理员（读者账户管理、统计接口都用这个）
@router.get("/api/users/readers")
def list_readers(admin: User = Depends(require_admin), db: Session = Depends(get_db)):
    ...

# 任意已登录用户（读者 + 管理员）
@router.get("/api/xxx")
def some_api(current_user: User = Depends(get_current_user)):
    ...
```

- `get_current_user`：解析请求头 `Authorization: Bearer <token>` → 校验 JWT → 查 `users` 表；无 Token / Token 无效或过期 → 401 `"未登录或登录已过期"`；账号被停用 → 403 `"账号已被停用，请联系管理员"`。返回 `User` ORM 对象。
- `require_admin`：在 `get_current_user` 基础上要求 `role == "admin"`，否则 403 `"当前用户没有操作权限"`。返回管理员 `User` 对象。

## 5. 全局异常处理方式

- 业务错误统一用 FastAPI 内置的 **`raise HTTPException(status_code, detail)`**，**没有自定义异常类**。
- `main.py` 注册了三个全局处理器，业务代码不需要 try/except 包装返回格式：
  1. `StarletteHTTPException` → `{"code": 状态码, "message": detail, "data": None}`（HTTP 状态码同步）；
  2. `RequestValidationError`（Pydantic 参数校验失败）→ 422，`{"code": 422, "message": "参数校验失败：字段 …", "data": None}`；
  3. `Exception` 兜底 → 500，`{"code": 500, "message": "服务器内部错误", "data": None}`。
- 所以 C 的接口里：参数格式问题交给 Pydantic schema 校验；业务规则不满足就 `raise HTTPException`；不要自己 return 错误 dict。

## 6. 依赖安装情况

- 依赖清单见 `requirements.txt`，在各自电脑 `library_backend` 目录下执行：

```bash
pip install -r requirements.txt
```

- 已包含：`fastapi`、`uvicorn[standard]`、`SQLAlchemy>=2.0`、`PyMySQL>=1.1`、`cryptography`、`bcrypt>=4.0`、`python-jose[cryptography]>=3.3`、`pydantic>=2.6`、`pydantic-settings>=2.2`、`httpx`、`pytest`。
- **两个注意点**：
  1. **JWT 用的是 `python-jose`，不是 PyJWT**。代码写法是 `from jose import jwt`；如果你的代码里写 `import jwt` / `jwt.encode(...)` 会 ImportError。
  2. 密码哈希**直接用的 `bcrypt` 库**（不是 passlib）。
- **建议 C 不要自己重新实现哈希和 Token**：读者管理接口里创建读者、重置密码，直接用：

```python
from services.auth_service import hash_password  # 明文 -> bcrypt 哈希
```

  其余照第 2~5 条写即可。
- B 的验证环境（2026-12-21）：已 `pip install -r requirements.txt`，`pytest tests/test_auth.py` 10 项全部通过；`uvicorn main:app` 启动后 `/api/health`、`/docs`、`/api/auth/login` 实测正常。本地联调数据库：等 C 的建表 SQL + 初始化 SQL 执行后，把 `.env.example` 复制为 `.env` 填上 MySQL 密码即可。
