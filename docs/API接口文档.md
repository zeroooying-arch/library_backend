# 图书管理系统 API 接口文档（V2.1）

| 项目 | 内容 |
|---|---|
| 文档版本 | V2.1（11.4 全部事项已确认，可作为开发依据） |
| 编写 / 维护 | B（FastAPI 后端负责人） |
| 更新日期 | 2026-12-21 |
| 编写依据 | ① 接口文档 V1.0 ②《图书管理系统项目需求与 ABC 三人具体分工》③ C 提供的《图书管理系统数据库结构说明及 API 对接规范》 |
| 适用对象 | A（Qt 前端）、B（FastAPI 后端）、C（MySQL 与辅助接口） |

> **本版最重要的变化**：接口字段与 C 的数据库结构（当前阶段 5 张表）对齐；**预约模块整体调整为二期（暂缓）**，因为 C 当前阶段不建预约相关数据表。详见文末「附录 B：V2.0 相对 V1.0 的变更清单」。

## 修订记录

| 版本 | 日期 | 修改人 | 说明 |
|---|---|---|---|
| V1.0 | 2026-12 | B | 初稿，覆盖八大模块 |
| V2.0 | 2026-12 | B | 对齐 C 数据库 5 张表字段名；统一借阅查询接口；新增读者类型、读者详情、管理员借阅记录查询等接口；补充 Token、分页、排序、校验顺序等约定；预约模块标记为二期 |
| V2.1 | 2026-12-21 | B | 11.4 全部待确认事项已确认（按 C 建议 / 初版默认执行）；按 C 文字版补全 `reader_types` 字段类型；明确下架图书统计口径与管理员添加读者初始密码规则 |

---

## 一、基本约定

### 1.1 技术架构

- 前端：Qt 6 Widgets / C++
- 后端：Python + FastAPI
- 数据库：MySQL 8（库名 `library`，字符集 `utf8mb4`）
- 通信方式：HTTP，数据格式统一 JSON

```
Qt 客户端 → HTTP 请求(JSON) → FastAPI 后端 → MySQL
```

Qt 前端**不直接连接 MySQL**，所有业务操作统一通过 FastAPI 接口完成。

### 1.2 接口基础地址

开发阶段：

```text
http://127.0.0.1:8000
```

Swagger 交互文档：`http://127.0.0.1:8000/docs`

后续部署到局域网或其他服务器时，只需修改 IP 和端口，接口路径不变。

### 1.3 请求与返回格式

- 请求体、响应体统一使用 JSON。
- 请求头：`Content-Type: application/json`
- 需要登录的接口在请求头携带 Token：

```http
Authorization: Bearer <token>
```

### 1.4 统一响应格式

成功：

```json
{
    "code": 200,
    "message": "操作成功",
    "data": {}
}
```

失败：

```json
{
    "code": 400,
    "message": "可借库存不足",
    "data": null
}
```

约定：

- `code`：业务状态码，与 HTTP 状态码保持一致。
- `message`：操作结果或错误原因，前端直接把 `message` 展示给用户。
- `data`：具体数据；失败时为 `null`。

### 1.5 状态码

| 状态码 | 含义 | 典型场景 |
|---|---|---|
| 200 | 操作成功 | — |
| 400 | 请求参数错误或业务规则不允许 | 库存不足、达到借阅上限、存在逾期、重复归还 |
| 401 | 未登录或 Token 无效 / 过期 | 未携带 Token、Token 过期 |
| 403 | 当前用户没有操作权限 | 读者访问管理员接口、访问他人记录、账号已停用 |
| 404 | 请求的数据不存在 | 图书 / 借阅记录 / 读者不存在 |
| 422 | 参数格式校验失败（FastAPI 默认） | 缺少必填字段、类型错误 |
| 500 | 服务器内部错误 | — |

> 说明：FastAPI + Pydantic 的格式校验错误默认返回 422，后端会通过全局异常处理器把返回值改写成统一格式 `{code: 422, message: "...", data: null}`。

### 1.6 数据格式约定

| 约定项 | 规则 |
|---|---|
| 日期 | `YYYY-MM-DD`，如 `2026-12-01` |
| 日期时间 | `YYYY-MM-DD HH:MM:SS`，如 `2026-12-01 10:00:00` |
| 金额 | 数字，保留两位小数，如 `59.00` |
| 布尔 | `true` / `false` |
| 空值 | `null` |
| 分页参数 | `page` 从 1 开始，默认 1；`page_size` 默认 10，范围 1~100 |
| 分页响应 | `{"total": 总数, "page": 页码, "page_size": 每页数量, "items": [...]}` |
| 字段命名 | 与数据库字段名保持一致（snake_case） |

各接口的**默认排序**在其「查询参数」中单独说明；未说明的分页接口默认按主键升序。

### 1.7 身份认证（Token）

- **生成**：登录成功后，后端用 JWT（算法 HS256）生成 Token，payload 包含 `sub`（user_id）、`role`、`exp`（过期时间戳）。签名密钥保存在配置文件中，不提交到代码仓库。
- **有效期**：24 小时（86400 秒）。过期后需重新登录。
- **传递**：所有需登录的接口携带 `Authorization: Bearer <token>`。
- **校验失败**：返回 HTTP 401，`{"code": 401, "message": "未登录或登录已过期", "data": null}`。
- **登出**：JWT 无服务端状态，Qt 端删除本地保存的 Token 即可（初版约定）。
- **密码存储**：全部使用 bcrypt 哈希存储（`password_hash` 字段），接口任何地方都不返回密码或哈希值。
- **权限校验顺序**：Token 无效 → 401；角色不符 → 403；操作的不是本人数据 → 403；数据不存在 → 404。

### 1.8 用户角色与读者类型

两种账户角色（`users.role`）：

| role | 说明 |
|---|---|
| `admin` | 图书管理员 |
| `reader` | 普通读者 |

读者类型（`reader_types` 表，接口通过 `type_code` / `type_name` 返回）：

| type_code | type_name | 最大在借数量 max_borrow_count | 借阅期限 loan_days | 最多续借次数 max_renew_count |
|---|---|---:|---:|---:|
| `undergraduate` | 本科生 | 5 | 30 天 | 1 |
| `postgraduate` | 研究生 | 8 | 45 天 | 1 |
| `teacher` | 教师 | 10 | 60 天 | 1 |

> 借阅规则**不写死在代码里**，统一从 `reader_types` 表读取。

**枚举值汇总**：

| 字段 | 取值 |
|---|---|
| `users.role` | `admin` / `reader` |
| `users.status` | `active`（正常）/ `disabled`（停用） |
| `books.status` | `active`（上架可借）/ `off_shelf`（已下架） |
| `borrow_records.status` | `borrowing`（借阅中）/ `returned`（已归还） |

**逾期统一判定口径**（后端各接口一致）：

```text
逾期记录：status = 'borrowing' AND due_date < 当前日期
逾期天数：当前日期 - due_date（应还日期当天不算逾期）
```

### 1.9 接口优先级与开发阶段

- **P0**（第二阶段起，最先开发）：环境搭建 + 登录认证 → 分类 → 图书 → 借阅 / 归还 / 我的借阅记录
- **P1**（第四阶段）：续借 → 逾期 → 读者管理 → 统计
- **P2**（二期，暂缓）：预约模块（需 C 先新增 `reservations`、`notifications` 表）

### 1.10 接口总览

| 编号 | 方法 | 路径 | 权限 | 负责人 | 优先级 |
|---|---|---|---|---|---|
| 2.1 | POST | `/api/auth/login` | 公开 | B | P0 |
| 2.2 | GET | `/api/auth/me` | 已登录 | B | P0 |
| 2.3 | PUT | `/api/auth/password` | 已登录 | B | P0 |
| 2.4 | GET | `/api/reader-types` | 已登录 | B | P0 |
| 3.1 | GET | `/api/categories` | 已登录 | B | P0 |
| 3.2 | POST | `/api/categories` | 管理员 | B | P0 |
| 3.3 | PUT | `/api/categories/{category_id}` | 管理员 | B | P0 |
| 3.4 | DELETE | `/api/categories/{category_id}` | 管理员 | B | P0 |
| 4.1 | GET | `/api/books` | 已登录 | B | P0 |
| 4.2 | GET | `/api/books/{book_id}` | 已登录 | B | P0 |
| 4.3 | POST | `/api/books` | 管理员 | B | P0 |
| 4.4 | PUT | `/api/books/{book_id}` | 管理员 | B | P0 |
| 4.5 | DELETE | `/api/books/{book_id}` | 管理员 | B | P0 |
| 5.1 | POST | `/api/borrow-records` | 读者 | B | P0 |
| 5.2 | GET | `/api/borrow-records/my` | 读者 | B | P0 |
| 5.3 | GET | `/api/borrow-records` | 管理员 | B | P1 |
| 5.4 | POST | `/api/borrow-records/{borrow_id}/return` | 管理员 | B | P0 |
| 5.5 | POST | `/api/borrow-records/{borrow_id}/renew` | 读者本人 | B | P1 |
| 6.1 | GET | `/api/overdue/my` | 读者 | B | P1 |
| 6.2 | GET | `/api/overdue` | 管理员 | B | P1 |
| 7.1 | GET | `/api/users/readers` | 管理员 | C | P1 |
| 7.2 | GET | `/api/users/readers/{user_id}` | 管理员 | C | P1 |
| 7.3 | POST | `/api/users/readers` | 管理员 | C | P1 |
| 7.4 | PUT | `/api/users/readers/{user_id}` | 管理员 | C | P1 |
| 7.5 | PUT | `/api/users/readers/{user_id}/status` | 管理员 | C | P1 |
| 7.6 | PUT | `/api/users/readers/{user_id}/reset-password` | 管理员 | C | P1 |
| 8.1 | GET | `/api/statistics/overview` | 管理员 | C | P1 |
| 8.2 | GET | `/api/statistics/borrow-trend` | 管理员 | C | P1 |
| 8.3 | GET | `/api/statistics/category` | 管理员 | C | P1 |
| 8.4 | GET | `/api/statistics/popular-books` | 管理员 | C | P1 |
| 9.x | — | `/api/reservations` 等 | — | B（二期） | P2 |

---

## 二、登录与认证模块（auth）

### 2.1 用户登录

```http
POST /api/auth/login
```

**权限：** 公开（无需 Token）

**功能：** 管理员或读者登录，成功后返回 Token 和用户信息。

**请求参数：**

| 字段 | 类型 | 必填 | 说明 |
|---|---|---|---|
| username | string | 是 | 登录账号 |
| password | string | 是 | 密码（明文提交，HTTPS/内网传输；后端与哈希比对） |

**请求示例：**

```json
{
    "username": "reader001",
    "password": "123456"
}
```

**成功返回：**

```json
{
    "code": 200,
    "message": "登录成功",
    "data": {
        "token": "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.xxx.yyy",
        "token_type": "Bearer",
        "expires_in": 86400,
        "user": {
            "user_id": 2,
            "username": "reader001",
            "real_name": "张三",
            "role": "reader",
            "reader_type_id": 1,
            "reader_type_code": "undergraduate",
            "reader_type_name": "本科生",
            "phone": "13800000000",
            "email": null,
            "status": "active",
            "created_at": "2026-12-01 10:00:00"
        }
    }
}
```

> 管理员登录时 `reader_type_id`、`reader_type_code`、`reader_type_name` 均为 `null`。

**业务规则：**

1. 账号不存在或密码错误 → 400，`"账号或密码错误"`（不区分提示，避免暴露账号是否存在）。
2. 账号已停用（`status = disabled`）→ 403，`"账号已被停用，请联系管理员"`。
3. 登录成功后生成 JWT（见 1.7）。

**涉及数据表：** `users`、`reader_types`

**常见错误：**

| 情况 | HTTP / code | message |
|---|---|---|
| 账号或密码错误 | 400 | 账号或密码错误 |
| 账号被停用 | 403 | 账号已被停用，请联系管理员 |
| 缺少字段 | 422 | 参数校验失败提示 |

### 2.2 获取当前用户信息

```http
GET /api/auth/me
```

**权限：** 已登录用户（返回的 `data` 与登录响应中的 `user` 对象结构完全相同，见 2.1）

**涉及数据表：** `users`、`reader_types`

> Qt 端启动时可用此接口校验本地保存的 Token 是否仍有效。

### 2.3 修改密码

```http
PUT /api/auth/password
```

**权限：** 已登录用户

**请求参数：**

| 字段 | 类型 | 必填 | 说明 |
|---|---|---|---|
| old_password | string | 是 | 原密码 |
| new_password | string | 是 | 新密码，长度 6~32 位 |

**请求示例：**

```json
{
    "old_password": "123456",
    "new_password": "654321"
}
```

**成功返回：**

```json
{
    "code": 200,
    "message": "密码修改成功",
    "data": null
}
```

**业务规则：**

1. 原密码与数据库哈希比对，不一致 → 400，`"原密码错误"`。
2. 新密码长度 6~32 位，且不能与原密码相同 → 400。
3. 修改成功后新密码以 bcrypt 哈希入库。
4. 初版约定：修改密码后旧 Token 在过期前仍可用（Qt 端修改成功后自行跳转重新登录）。

**涉及数据表：** `users`

### 2.4 查询读者类型规则

```http
GET /api/reader-types
```

**权限：** 已登录用户

**功能：** 返回三种读者类型的借阅规则，供 Qt 端展示（如读者首页显示"你的借阅上限/期限"）以及调试使用；后端业务校验直接从该表读取。

> 数据库字段类型（C 已确认）：`type_code VARCHAR(30)`、`type_name VARCHAR(30)`、`max_borrow_count / loan_days / max_renew_count INT UNSIGNED`。

**成功返回：**

```json
{
    "code": 200,
    "message": "查询成功",
    "data": [
        {
            "reader_type_id": 1,
            "type_code": "undergraduate",
            "type_name": "本科生",
            "max_borrow_count": 5,
            "loan_days": 30,
            "max_renew_count": 1
        },
        {
            "reader_type_id": 2,
            "type_code": "postgraduate",
            "type_name": "研究生",
            "max_borrow_count": 8,
            "loan_days": 45,
            "max_renew_count": 1
        },
        {
            "reader_type_id": 3,
            "type_code": "teacher",
            "type_name": "教师",
            "max_borrow_count": 10,
            "loan_days": 60,
            "max_renew_count": 1
        }
    ]
}
```

**涉及数据表：** `reader_types`

---

## 三、图书分类模块（categories）

### 3.1 查询分类列表

```http
GET /api/categories
```

**权限：** 已登录用户

**功能：** 返回全部分类（不分页，按 `category_id` 升序）。

**成功返回：**

```json
{
    "code": 200,
    "message": "查询成功",
    "data": [
        {
            "category_id": 1,
            "category_name": "计算机",
            "description": "计算机相关图书",
            "created_at": "2026-12-01 10:00:00"
        }
    ]
}
```

**涉及数据表：** `categories`

### 3.2 添加分类

```http
POST /api/categories
```

**权限：** 管理员

**请求参数：**

| 字段 | 类型 | 必填 | 说明 |
|---|---|---|---|
| category_name | string | 是 | 分类名称，最长 50，不能重复 |
| description | string | 否 | 分类描述，最长 255 |

**请求示例：**

```json
{
    "category_name": "计算机",
    "description": "计算机相关图书"
}
```

**成功返回：** `data` 为新创建的分类对象（结构同 3.1 的单个元素）。

**业务规则：**

1. `category_name` 必填、去首尾空格后非空、全局唯一 → 重复返回 400，`"分类名称已存在"`。

**涉及数据表：** `categories`

### 3.3 修改分类

```http
PUT /api/categories/{category_id}
```

**权限：** 管理员

**请求参数：** `category_name`（可选，修改时不能与其他分类重名）、`description`（可选）。

**成功返回：** `data` 为修改后的分类对象。分类不存在 → 404。

**涉及数据表：** `categories`

### 3.4 删除分类

```http
DELETE /api/categories/{category_id}
```

**权限：** 管理员

**业务规则：**

1. 分类不存在 → 404。
2. 该分类下仍有图书（含已下架图书，因为它们仍属于该分类）→ 400，`"该分类下仍有 N 本图书，无法删除"`。

**成功返回：**

```json
{
    "code": 200,
    "message": "删除成功",
    "data": null
}
```

**涉及数据表：** `categories`、`books`

---

## 四、图书管理模块（books）

### 4.0 图书对象说明（BookOut）

列表与详情共用以下字段，各接口不再重复列出：

| 字段 | 类型 | 说明 |
|---|---|---|
| book_id | int | 图书 ID |
| isbn | string / null | ISBN，允许为空；填写时必须唯一 |
| title | string | 书名 |
| author | string | 作者 |
| publisher | string / null | 出版社 |
| publish_date | string / null | 出版日期，`YYYY-MM-DD` |
| category_id | int | 分类 ID |
| category_name | string | 分类名称（联表查询得到） |
| price | number / null | 价格 |
| total_stock | int | 馆藏总册数 |
| available_stock | int | 当前可借册数 |
| description | string / null | 图书简介（**列表接口不返回**，仅详情返回） |
| status | string | `active` 上架 / `off_shelf` 下架 |
| created_at | string | 创建时间（仅详情返回） |
| updated_at | string | 修改时间（仅详情返回） |

### 4.1 查询图书列表

```http
GET /api/books
```

**权限：** 已登录用户

**查询参数：**

| 参数 | 类型 | 必填 | 说明 |
|---|---|---|---|
| keyword | string | 否 | 关键词，模糊匹配 `title` / `author` / `isbn` / `publisher` |
| category_id | int | 否 | 按分类筛选 |
| status | string | 否 | `active` / `off_shelf`。**仅管理员有效**；读者无论是否传参都只能看到 `active` 上架图书 |
| page | int | 否 | 页码，默认 1 |
| page_size | int | 否 | 每页数量，默认 10，最大 100 |

**默认排序：** `book_id` 升序。

**请求示例：**

```http
GET /api/books?keyword=计算机网络&category_id=1&page=1&page_size=10
```

**成功返回：**

```json
{
    "code": 200,
    "message": "查询成功",
    "data": {
        "total": 2,
        "page": 1,
        "page_size": 10,
        "items": [
            {
                "book_id": 1,
                "isbn": "9787111111111",
                "title": "计算机网络",
                "author": "谢希仁",
                "publisher": "电子工业出版社",
                "publish_date": "2021-06-01",
                "category_id": 1,
                "category_name": "计算机",
                "price": 59.00,
                "total_stock": 5,
                "available_stock": 3,
                "status": "active"
            }
        ]
    }
}
```

**涉及数据表：** `books`、`categories`

### 4.2 查询图书详情

```http
GET /api/books/{book_id}
```

**权限：** 已登录用户

**功能：** 返回完整图书对象（含 `description`、`created_at`、`updated_at`）。

**业务规则：**

1. 图书不存在 → 404。
2. 读者查询已下架图书 → 404（对读者不可见）；管理员可正常查看。

**涉及数据表：** `books`、`categories`

### 4.3 添加图书

```http
POST /api/books
```

**权限：** 管理员

**请求参数：**

| 字段 | 类型 | 必填 | 说明 |
|---|---|---|---|
| isbn | string | 否 | ISBN，最长 20；填写时全局唯一 |
| title | string | 是 | 书名，最长 200 |
| author | string | 是 | 作者，最长 100 |
| category_id | int | 是 | 所属分类 ID，必须存在 |
| publisher | string | 否 | 出版社，最长 100 |
| publish_date | string | 否 | 出版日期 `YYYY-MM-DD` |
| price | number | 否 | 价格，不能为负，最多两位小数 |
| total_stock | int | 是 | 馆藏总册数，不能为负 |
| description | string | 否 | 图书简介 |

**请求示例：**

```json
{
    "isbn": "9787111111111",
    "title": "计算机网络",
    "author": "谢希仁",
    "publisher": "电子工业出版社",
    "publish_date": "2021-06-01",
    "category_id": 1,
    "price": 59.00,
    "total_stock": 5,
    "description": "计算机网络相关教材"
}
```

**成功返回：** 200，`message` 为 `"添加成功"`，`data` 为创建后的图书对象（含 `available_stock = total_stock`）。

**业务规则：**

1. 必填字段校验（title、author、category_id、total_stock）。
2. `category_id` 对应分类必须存在 → 否则 400，`"分类不存在"`。
3. `isbn` 填写时不能与已有图书重复 → 400，`"ISBN 已存在"`。
4. `total_stock >= 0`；`price >= 0`。
5. 新增时 `available_stock = total_stock`，`status` 默认 `active`。

**涉及数据表：** `books`、`categories`

### 4.4 修改图书信息

```http
PUT /api/books/{book_id}
```

**权限：** 管理员

**功能：** 修改图书基本信息、库存和上架状态。请求体中只传需要修改的字段（部分更新）。

**可修改字段：** `isbn`、`title`、`author`、`category_id`、`publisher`、`publish_date`、`price`、`total_stock`、`description`、`status`（`active` 可重新上架 / `off_shelf` 下架）。

**库存修改规则（重点）：**

```
已借出数量 = 原 total_stock - 原 available_stock
新 total_stock 必须 >= 已借出数量，否则 400："总库存不能小于已借出数量（X 本）"
修改后 available_stock = 新 total_stock - 已借出数量
```

> 接口**不允许直接修改 `available_stock`**，它只能由总库存和借出数量推导，保证 `0 <= available_stock <= total_stock` 始终成立。

**其他校验：**

1. 图书不存在 → 404。
2. `category_id` 修改时必须存在。
3. `isbn` 修改时不能与其他图书重复（排除自身）。
4. 已下架图书可正常修改；`status` 改回 `active` 即重新上架。

**成功返回：** `message` 为 `"修改成功"`，`data` 为修改后的图书对象。

**涉及数据表：** `books`、`categories`

### 4.5 下架图书

```http
DELETE /api/books/{book_id}
```

**权限：** 管理员

**功能：** **软删除（下架）**：将 `status` 置为 `off_shelf`，不物理删除记录，历史借阅记录全部保留。

**业务规则：**

1. 图书不存在 → 404。
2. 已经是 `off_shelf` → 400，`"图书已处于下架状态"`。
3. 存在未归还借阅记录的图书**可以下架**（下架后不能再被借阅，但不影响已借出图书的归还和续借）；历史记录保留。
4. 下架后读者端查询不到该书；管理员仍可查询并重新上架（4.4）。

**成功返回：**

```json
{
    "code": 200,
    "message": "下架成功",
    "data": null
}
```

**涉及数据表：** `books`

---

## 五、借阅模块（borrow-records）

### 5.0 借阅记录对象说明

**读者视角（BorrowRecordOut）：**

| 字段 | 类型 | 说明 |
|---|---|---|
| borrow_id | int | 借阅记录 ID |
| book_id | int | 图书 ID |
| book_title | string | 书名 |
| borrow_date | string | 借阅日期 |
| due_date | string | 应还日期 |
| return_date | string / null | 实际归还日期，未归还为 null |
| status | string | `borrowing` / `returned` |
| renew_count | int | 已续借次数 |
| overdue_days | int | 逾期天数（未归还且 `due_date < 今天` 时计算，否则为 0） |

**管理员视角（BorrowRecordAdminOut）** 在上表基础上增加读者信息：`user_id`、`username`、`real_name`。

### 5.1 借阅图书

```http
POST /api/borrow-records
```

**权限：** 已登录读者（管理员调用返回 403，初版约定管理员不能代借）

**请求参数：**

| 字段 | 类型 | 必填 | 说明 |
|---|---|---|---|
| book_id | int | 是 | 要借阅的图书 ID |

**请求示例：**

```json
{
    "book_id": 1
}
```

**成功返回：**

```json
{
    "code": 200,
    "message": "借阅成功",
    "data": {
        "borrow_id": 101,
        "book_id": 1,
        "book_title": "计算机网络",
        "borrow_date": "2026-12-21",
        "due_date": "2027-01-20",
        "status": "borrowing",
        "renew_count": 0
    }
}
```

**业务检查（按顺序，任一不满足即返回对应错误）：**

| 顺序 | 检查项 | 失败返回 |
|---|---|---|
| 1 | 当前账号是否正常 | 403 `"账号已被停用，无法借阅"` |
| 2 | 图书是否存在 | 404 `"图书不存在"` |
| 3 | 图书是否上架（`status = active`） | 400 `"图书已下架，无法借阅"` |
| 4 | 是否已借过该书且未归还（暂定规则，见待确认第 3 条） | 400 `"您已借阅该书且尚未归还"` |
| 5 | 可借库存是否 > 0 | 400 `"可借库存不足"` |
| 6 | 当前在借数量（`status = borrowing` 的记录数）是否 < `max_borrow_count` | 400 `"已达到最大借阅数量（X 本）"` |
| 7 | 是否存在逾期未还图书（`borrowing` 且 `due_date < 今天`） | 400 `"存在逾期未还图书，请先归还后再借阅"` |

**借阅成功后（必须在同一个数据库事务中）：**

1. 插入 `borrow_records` 记录：`borrow_date = 今天`；`due_date = 今天 + loan_days`（从 `reader_types` 读取）；`status = 'borrowing'`；`renew_count = 0`；`return_date = null`。
2. `books.available_stock` 减 1（更新语句须带条件 `available_stock > 0`，并对该图书行加锁，防止并发超借）。
3. 任一步失败则整体回滚。

**涉及数据表：** `users`、`reader_types`、`books`、`borrow_records`

### 5.2 查询我的借阅记录

```http
GET /api/borrow-records/my
```

**权限：** 读者本人（只返回当前登录读者的记录）

**功能：** 查询当前借阅中或历史的借阅记录，返回分页结构。

**查询参数：**

| 参数 | 类型 | 必填 | 说明 |
|---|---|---|---|
| status | string | 否 | `borrowing` 只看当前借阅；`returned` 只看历史记录；不传为全部 |
| page | int | 否 | 默认 1 |
| page_size | int | 否 | 默认 10，最大 100 |

**默认排序：** `borrow_date` 降序、`borrow_id` 降序（最新的在前）。

**成功返回（结构示例）：**

```json
{
    "code": 200,
    "message": "查询成功",
    "data": {
        "total": 3,
        "page": 1,
        "page_size": 10,
        "items": [
            {
                "borrow_id": 101,
                "book_id": 1,
                "book_title": "计算机网络",
                "borrow_date": "2026-12-01",
                "due_date": "2026-12-31",
                "return_date": null,
                "status": "borrowing",
                "renew_count": 0,
                "overdue_days": 0
            }
        ]
    }
}
```

**涉及数据表：** `borrow_records`、`books`

> 变更说明：V1.0 的 `/api/borrow-records/current` 与 `/api/borrow-records/history` 合并为本接口（用 `status` 参数区分），减少接口数量并统一分页。

### 5.3 管理员查询全部借阅记录

```http
GET /api/borrow-records
```

**权限：** 管理员

**功能：** 管理员分页查询所有读者的借阅记录（"借阅记录管理 / 归还管理"页面使用）。

**查询参数：**

| 参数 | 类型 | 必填 | 说明 |
|---|---|---|---|
| reader_id | int | 否 | 按读者 ID 筛选 |
| book_id | int | 否 | 按图书 ID 筛选 |
| status | string | 否 | `borrowing` / `returned`（只看"待归还"就传 `borrowing`） |
| keyword | string | 否 | 模糊匹配：读者账号 / 读者姓名 / 书名 |
| page | int | 否 | 默认 1 |
| page_size | int | 否 | 默认 10，最大 100 |

**默认排序：** `borrow_date` 降序、`borrow_id` 降序。

**成功返回：** 分页结构，`items` 为 BorrowRecordAdminOut：

```json
{
    "borrow_id": 101,
    "user_id": 2,
    "username": "reader001",
    "real_name": "张三",
    "book_id": 1,
    "book_title": "计算机网络",
    "borrow_date": "2026-12-01",
    "due_date": "2026-12-31",
    "return_date": null,
    "status": "borrowing",
    "renew_count": 0,
    "overdue_days": 0
}
```

**涉及数据表：** `borrow_records`、`users`、`books`

### 5.4 管理员归还图书（归还确认）

```http
POST /api/borrow-records/{borrow_id}/return
```

**权限：** 管理员

**功能：** 管理员确认读者已归还图书（无请求体）。

**业务规则：**

1. 借阅记录不存在 → 404，`"借阅记录不存在"`。
2. 记录已归还（`status = returned`）→ 400，`"该借阅记录已归还，不能重复归还"`。
3. 归还操作（同一个数据库事务）：
   - `borrow_records`：`return_date = 今天`，`status = 'returned'`，更新 `updated_at`。
   - `books.available_stock` 加 1（须保证不超过 `total_stock`，更新语句带条件 `available_stock < total_stock`；同时对图书行加锁）。
   - 任一步失败整体回滚。
4. 已下架图书被归还时，库存照常 +1（不超过总库存），但该书仍保持下架状态。
5. 归还后该读者的逾期状态即时解除（逾期是计算出来的，不需落库）。
6. **二期扩展点**：归还成功后若该书存在有效预约队列，则触发队首预约提醒（当前阶段无预约表，跳过）。

**成功返回：**

```json
{
    "code": 200,
    "message": "归还成功",
    "data": {
        "borrow_id": 101,
        "user_id": 2,
        "username": "reader001",
        "real_name": "张三",
        "book_id": 1,
        "book_title": "计算机网络",
        "borrow_date": "2026-12-01",
        "due_date": "2026-12-31",
        "return_date": "2026-12-21",
        "status": "returned",
        "renew_count": 0,
        "overdue_days": 0
    }
}
```

**涉及数据表：** `borrow_records`、`books`

### 5.5 续借图书

```http
POST /api/borrow-records/{borrow_id}/renew
```

**权限：** 借阅该记录的读者本人（管理员调用返回 403，初版约定管理员不能代续；操作他人记录返回 403，`"只能续借自己的借阅记录"`）

**功能：** 读者对自己尚未归还的借阅记录申请续借（无请求体）。

**业务检查：**

| 顺序 | 检查项 | 失败返回 |
|---|---|---|
| 1 | 借阅记录是否存在 | 404 `"借阅记录不存在"` |
| 2 | 是否本人记录 | 403 `"只能续借自己的借阅记录"` |
| 3 | 是否尚未归还（`status = borrowing`） | 400 `"该借阅记录已归还，无法续借"` |
| 4 | 是否已逾期（`due_date < 今天`） | 400 `"图书已逾期，无法续借"` |
| 5 | 续借次数是否达到上限（`renew_count >= max_renew_count`） | 400 `"已达到最多续借次数"` |
| 6 | 该书是否存在其他读者的有效预约（**二期检查**，当前无预约表跳过） | 400 `"该书已被预约，无法续借"` |

**续借规则：**

- 续借成功：`due_date = 原 due_date + loan_days`（按该读者类型标准借阅期限顺延，从原应还日期算起，不是从今天算）；`renew_count = renew_count + 1`。
- 续借**不新建**借阅记录，只更新原记录。

**成功返回：**

```json
{
    "code": 200,
    "message": "续借成功",
    "data": {
        "borrow_id": 101,
        "book_id": 1,
        "book_title": "计算机网络",
        "due_date": "2027-01-30",
        "renew_count": 1
    }
}
```

**涉及数据表：** `borrow_records`、`reader_types`（二期加 `reservations`）

---

## 六、逾期模块（overdue）

> 逾期不单独存储状态，所有逾期数据均由 `borrow_records` 实时计算：
> `status = 'borrowing' AND due_date < 当前日期`，逾期天数 `= 当前日期 - due_date`。

### 6.1 查询我的逾期记录

```http
GET /api/overdue/my
```

**权限：** 读者本人

**功能：** 返回当前登录读者所有未归还的逾期记录（不分页，数组）。

**默认排序：** `due_date` 升序（逾期最久的在前）。

**成功返回：**

```json
{
    "code": 200,
    "message": "查询成功",
    "data": [
        {
            "borrow_id": 101,
            "book_id": 1,
            "book_title": "计算机网络",
            "borrow_date": "2026-11-01",
            "due_date": "2026-11-20",
            "overdue_days": 31
        }
    ]
}
```

**涉及数据表：** `borrow_records`、`books`

### 6.2 管理员查询所有逾期记录

```http
GET /api/overdue
```

**权限：** 管理员

**查询参数：**

| 参数 | 类型 | 必填 | 说明 |
|---|---|---|---|
| keyword | string | 否 | 模糊匹配：读者姓名 / 读者账号 / 书名 |
| page | int | 否 | 默认 1 |
| page_size | int | 否 | 默认 10，最大 100 |

**默认排序：** 逾期天数降序（`due_date` 升序）。

**成功返回：** 分页结构，`items`：

```json
{
    "borrow_id": 101,
    "user_id": 2,
    "username": "reader001",
    "real_name": "张三",
    "book_id": 1,
    "book_title": "计算机网络",
    "borrow_date": "2026-11-01",
    "due_date": "2026-11-20",
    "overdue_days": 31
}
```

**业务说明：**

- 逾期天数由后端计算，前端不自行计算。
- 有未归还逾期图书的读者禁止继续借阅（在 5.1 中校验）；归还全部逾期图书后自动恢复借阅资格。
- 当前阶段不涉及罚款功能。

**涉及数据表：** `borrow_records`、`users`、`books`

---

## 七、读者账户管理模块（users）

> 本模块主要由 **C** 负责实现，但必须使用 B 提供的项目结构、数据库连接、响应格式与权限依赖，统一集成在 `library_backend/` 中，不另建后端服务。

### 7.0 用户对象说明（UserOut）

登录、`/auth/me`、读者管理各接口共用（**永不包含 `password_hash`**）：

```json
{
    "user_id": 2,
    "username": "reader001",
    "real_name": "张三",
    "role": "reader",
    "reader_type_id": 1,
    "reader_type_code": "undergraduate",
    "reader_type_name": "本科生",
    "phone": "13800000000",
    "email": null,
    "status": "active",
    "created_at": "2026-12-01 10:00:00"
}
```

### 7.1 查询读者列表

```http
GET /api/users/readers
```

**权限：** 管理员

**功能：** 分页查询所有 `role = reader` 的用户（不包含管理员账号）。

**查询参数：**

| 参数 | 类型 | 必填 | 说明 |
|---|---|---|---|
| keyword | string | 否 | 模糊匹配 `username` / `real_name` |
| reader_type_id | int | 否 | 按读者类型筛选（也可用 `reader_type_code`，二选一） |
| reader_type_code | string | 否 | `undergraduate` / `postgraduate` / `teacher` |
| status | string | 否 | `active` / `disabled` |
| page | int | 否 | 默认 1 |
| page_size | int | 否 | 默认 10，最大 100 |

**默认排序：** `user_id` 升序。

**成功返回：** 分页结构，`items` 为 UserOut。

**涉及数据表：** `users`、`reader_types`

### 7.2 查询单个读者详情

```http
GET /api/users/readers/{user_id}
```

**权限：** 管理员

**业务规则：** 用户不存在或该用户是管理员（`role = admin`）→ 404。

**成功返回：** `data` 为 UserOut。

**涉及数据表：** `users`、`reader_types`

### 7.3 添加读者

```http
POST /api/users/readers
```

**权限：** 管理员

**请求参数：**

| 字段 | 类型 | 必填 | 说明 |
|---|---|---|---|
| username | string | 是 | 登录账号，最长 50，全局唯一 |
| password | string | 是 | 初始密码，长度 6~32 |
| real_name | string | 是 | 真实姓名，最长 50 |
| reader_type_id | int | 是* | 读者类型 ID |
| reader_type_code | string | 是* | 读者类型代码，与 `reader_type_id` 二选一 |
| phone | string | 否 | 联系电话，最长 20 |
| email | string | 否 | 邮箱，最长 100 |

**请求示例：**

```json
{
    "username": "reader002",
    "password": "123456",
    "real_name": "李四",
    "reader_type_code": "postgraduate",
    "phone": "13800000000"
}
```

**业务规则：**

1. `username` 不能与任何已有账号（含管理员）重复 → 400 `"账号已存在"`。
2. 读者类型必须存在。
3. `role` 固定为 `reader`（接口不接受 role 参数，防止误建管理员）。
4. 密码以 bcrypt 哈希存入 `password_hash`。
5. `status` 默认 `active`。
6. **初始密码规则（已确认）**：初始密码由管理员在添加读者时设定（必填，6~32 位）；初版**不要求**读者首次登录强制修改密码。

**成功返回：** 200，`message` 为 `"添加成功"`，`data` 为新建读者 UserOut。

**涉及数据表：** `users`、`reader_types`

### 7.4 修改读者信息

```http
PUT /api/users/readers/{user_id}
```

**权限：** 管理员

**功能：** 修改读者基本信息（部分更新），可修改：`real_name`、`phone`、`email`、`reader_type_id`（或 `reader_type_code`）。

**业务规则：**

1. 读者不存在或目标是管理员 → 404。
2. 修改读者类型只影响之后新建的借阅记录；**已有借阅记录的 `due_date` 不变**（C 建议，待确认）。
3. 不能通过此接口修改 `username`、`password`、`role`、`status`（改状态用 7.5，重置密码用 7.6）。

**成功返回：** `message` 为 `"修改成功"`，`data` 为修改后的 UserOut。

**涉及数据表：** `users`、`reader_types`

### 7.5 启用 / 禁用读者账户

```http
PUT /api/users/readers/{user_id}/status
```

**权限：** 管理员

**请求参数：**

| 字段 | 类型 | 必填 | 说明 |
|---|---|---|---|
| status | string | 是 | `active`（启用）或 `disabled`（禁用） |

**请求示例：**

```json
{
    "status": "disabled"
}
```

**业务规则：**

1. 读者不存在或目标是管理员 → 404。
2. 禁用后：该读者不能登录、不能办理借阅（已借出的书仍可正常归还，管理员操作不受影响）。
3. 禁用不影响其已有借阅记录和预约记录（二期）。

**成功返回：** `message` 为 `"状态修改成功"`，`data` 为修改后的 UserOut。

**涉及数据表：** `users`

### 7.6 重置读者密码

```http
PUT /api/users/readers/{user_id}/reset-password
```

**权限：** 管理员

**请求参数：**

| 字段 | 类型 | 必填 | 说明 |
|---|---|---|---|
| new_password | string | 是 | 新密码，长度 6~32 |

**业务规则：**

1. 读者不存在或目标是管理员 → 404。
2. 新密码哈希后写入 `password_hash`；管理员不需要知道原密码。

**成功返回：** 200，`message` 为 `"密码重置成功"`，`data` 为 `null`。

**涉及数据表：** `users`

---

## 八、统计信息模块（statistics）

> 本模块主要由 **C** 负责实现，集成到 B 的 FastAPI 项目中。所有接口仅管理员可用。
> **统计口径**与 C 的数据库说明保持一致：

| 指标 | 口径 |
|---|---|
| 图书种类总数 | `COUNT(books.book_id)` |
| 馆藏总册数 | `SUM(books.total_stock)` |
| 当前可借数量 | `SUM(books.available_stock)` |
| 当前借阅数量 | `borrow_records` 中 `status = 'borrowing'` 的记录数 |
| 读者总人数 | `users` 中 `role = 'reader'` 的账号数 |
| 逾期记录数 | 未归还且 `due_date < 当前日期` 的记录数 |
| 借阅 / 归还数量 | 按 `borrow_date` / `return_date` 分组计数 |

### 8.1 获取首页统计数据

```http
GET /api/statistics/overview
```

**权限：** 管理员

**成功返回：**

```json
{
    "code": 200,
    "message": "获取成功",
    "data": {
        "book_count": 120,
        "total_stock": 1000,
        "available_stock": 800,
        "current_borrows": 200,
        "reader_count": 150,
        "overdue_count": 12
    }
}
```

**字段说明：**

| 字段 | 说明 |
|---|---|
| book_count | 图书种类总数（`books` 表记录数，**含下架图书**） |
| total_stock | 馆藏总册数（`SUM(total_stock)`，**含下架图书**，下架图书保留总库存记录） |
| available_stock | 当前可借册数（**仅统计 `status = active` 的上架图书**，下架图书不计入） |
| current_borrows | 当前借阅中数量 |
| reader_count | 读者总人数（`role = reader`，**含已停用账号**） |
| overdue_count | 当前逾期记录数 |

> 下架图书统计口径（C 建议，已确认）：下架图书保留记录并计入 `book_count` / `total_stock`，但不计入 `available_stock`。
> V2.0 新增 `book_count`，与馆藏总册数分开（C 特别说明"种类总数"和"总册数"是两个概念）。

### 8.2 获取借阅趋势

```http
GET /api/statistics/borrow-trend
```

**权限：** 管理员

**查询参数：**

| 参数 | 类型 | 必填 | 说明 |
|---|---|---|---|
| period | string | 否 | `day`（按日）或 `month`（按月），默认 `day` |
| start_date | string | 否 | 起始日期 `YYYY-MM-DD`；`day` 默认最近 30 天，`month` 默认最近 12 个月 |
| end_date | string | 否 | 结束日期 `YYYY-MM-DD`，默认今天 |

**成功返回：** 按时间升序排列；**没有数据的日期/月份补 0**（方便 Qt 画图）：

```json
{
    "code": 200,
    "message": "获取成功",
    "data": [
        {
            "date": "2026-12-01",
            "borrow_count": 5,
            "return_count": 3
        },
        {
            "date": "2026-12-02",
            "borrow_count": 0,
            "return_count": 2
        }
    ]
}
```

> `period = month` 时 `date` 形如 `"2026-12"`。

### 8.3 获取分类统计

```http
GET /api/statistics/category
```

**权限：** 管理员

**成功返回：** 每个分类同时给出**图书种类数**和**馆藏册数**（C 建议）：

```json
{
    "code": 200,
    "message": "获取成功",
    "data": [
        {
            "category_id": 1,
            "category_name": "计算机",
            "book_count": 20,
            "total_stock": 100
        }
    ]
}
```

**排序：** `book_count` 降序。

### 8.4 获取热门图书排行

```http
GET /api/statistics/popular-books
```

**权限：** 管理员

**查询参数：**

| 参数 | 类型 | 必填 | 说明 |
|---|---|---|---|
| limit | int | 否 | 返回前 N 本，默认 10，最大 50 |

**统计口径：** `borrow_count` = 该书在 `borrow_records` 中的历史借阅次数（含借阅中与已归还）。

**成功返回：**

```json
{
    "code": 200,
    "message": "获取成功",
    "data": [
        {
            "book_id": 1,
            "title": "计算机网络",
            "author": "谢希仁",
            "category_name": "计算机",
            "borrow_count": 25
        }
    ]
}
```

**排序：** `borrow_count` 降序。

**涉及数据表（统计模块）：** `books`、`categories`、`users`、`borrow_records`

---

## 九、预约模块（reservations）——二期 · 暂缓

> **C 的数据库说明明确：当前阶段暂不开发预约功能**，当前 5 张表（users、reader_types、categories、books、borrow_records）中没有预约相关表。
> 因此本模块从 V1.0 的正式接口**整体降级为二期预留设计**：接口路径和结构先保留在此，待借还业务稳定、C 新增 `reservations`（及 `notifications`）表后再启用与细化。Qt 端第一阶段的读者首页/导航可以预留入口，但不需要开发预约页面。

**二期接口草案（沿用 V1.0 设计，届时再审核）：**

| 方法 | 路径 | 权限 | 说明 |
|---|---|---|---|
| POST | `/api/reservations` | 读者 | 预约图书（仅当 `available_stock = 0`；不能重复预约同一本书） |
| GET | `/api/reservations/my` | 读者 | 我的预约：图书信息、预约时间、排队位置、预约状态、领取截止时间 |
| DELETE | `/api/reservations/{reservation_id}` | 读者本人 | 取消自己的有效预约 |
| GET | `/api/reservations` | 管理员 | 查询预约队列（支持按 `book_id` 筛选） |

**二期业务规则（沿用全组统一业务规则）：**

- 多个读者预约同一本书按预约时间排队（先到先得）。
- 图书归还后通知队首读者，保留 2 天领取时间；过期未领取则释放并通知下一位。
- 预约 ≠ 借阅，实际办理借阅后才生成借阅记录。
- 预约到期处理由后端定时任务完成，不需要 Qt 调用额外接口。
- 启用后需在 5.1 借阅、5.4 归还、5.5 续借中补充预约相关校验/处理（见各接口"二期扩展点"）。

**二期启用前需 C 新增的表（建议，供参考）：**

```text
reservations 预约表
  reservation_id   PK 自增
  user_id          FK -> users
  book_id          FK -> books
  reserve_time     DATETIME   预约时间
  status           VARCHAR(20)  waiting / ready / fulfilled / expired / cancelled
  ready_time       DATETIME   轮到该读者的时间（可空）
  expire_time      DATETIME   领取截止时间（可空，= ready_time + 2 天）

notifications 通知表（可选）
  notification_id  PK 自增
  user_id          FK -> users
  content          VARCHAR(255)
  created_at       DATETIME
  is_read          TINYINT 默认 0
```

---

## 十、接口权限汇总

| 模块 / 能力 | 普通读者 | 管理员 |
|---|---|---|
| 登录 / 获取个人信息 / 修改密码 | 可以（仅自己） | 可以（仅自己） |
| 查询读者类型规则 | 可以 | 可以 |
| 查询图书、图书详情 | 可以（仅上架图书） | 可以（含下架图书） |
| 添加 / 修改 / 下架图书 | 不可以 | 可以 |
| 查询分类 | 可以 | 可以 |
| 分类管理（增删改） | 不可以 | 可以 |
| 借阅图书 | 可以 | 不可以（初版约定，不代借） |
| 查询我的借阅记录 | 只能查看自己 | — |
| 管理员查询全部借阅记录 | 不可以 | 可以 |
| 归还确认 | 不可以 | 可以 |
| 续借 | 只能续借自己的记录 | 不可以（初版约定，不代续） |
| 查询我的逾期记录 | 只能查看自己 | — |
| 查询全部逾期记录 | 不可以 | 可以 |
| 读者账户管理 | 不可以 | 可以 |
| 统计信息 | 不可以 | 可以 |
| 预约（二期） | 可以（仅自己） | 可以查看队列 |

---

## 十一、开发与联调约定

### 11.1 分工边界（摘要）

| 工作内容 | 主要负责人 | 配合 |
|---|---|---|
| FastAPI 项目结构、统一响应格式、异常处理、Swagger | B | C |
| 登录与权限验证 | B | C |
| 图书管理、分类接口 | B | C |
| 借阅、归还、续借、逾期（核心业务） | B | C |
| 数据库表结构、建表 SQL、初始化数据 | C | B（审核） |
| 读者管理辅助接口、统计接口 | C | B（整合） |
| API 接口文档 | B | A、C |
| Qt 页面与网络请求 | A | B |

### 11.2 接口开发顺序（与需求文档阶段对应）

1. **第二阶段**：数据库连接 + 统一响应/异常 + 登录认证（2.1~2.3）+ 读者类型（2.4）
2. **第三阶段**：分类（3.x）→ 图书查询/详情/管理（4.x）→ 借阅（5.1）→ 归还（5.4）→ 我的借阅记录（5.2）
3. **第四阶段**：续借（5.5）→ 逾期（6.x）→ 管理员借阅记录（5.3）→ 读者管理（7.x，C）→ 统计（8.x，C）
4. **第五阶段**：Qt 与 FastAPI 全面联调 + 异常测试
5. **二期（P2）**：预约模块（9.x）

### 11.3 对 A（Qt 前端）的约定

- 所有请求通过 `QNetworkAccessManager` 发送，JSON 序列化使用 `QJsonDocument`。
- 登录成功保存 `token`，后续请求头加 `Authorization: Bearer <token>`。
- 收到 401 统一跳转登录页；其余错误直接展示 `message` 字段。
- 网络连接失败/超时需单独提示（与业务错误区分）。
- **不要**在前端自己计算逾期天数和排队位置，均以后端返回为准。

### 11.4 已确认事项（2026-12-21）

以下事项已在小组内确认，作为开发依据（结论：按 C 的建议或初版 / 默认约定执行，不再改动）：

| 序号 | 事项 | 确认结论 |
|---|---|---|
| 1 | `reader_types` 表字段类型 | 已按 C 文字版确认：`type_code VARCHAR(30)`、`type_name VARCHAR(30)`、`max_borrow_count / loan_days / max_renew_count INT UNSIGNED`（`max_renew_count` 默认 1） |
| 2 | ISBN 规则 | 允许为空；填写时全局唯一（C 建议） |
| 3 | 同一读者同一本书 | 只能存在一条未归还记录（C 建议；5.1 按此校验） |
| 4 | 下架图书统计口径 | 计入 `book_count` / `total_stock`（保留总库存记录）；不计入 `available_stock`（C 建议） |
| 5 | 读者类型变更 | 只影响之后新建的借阅记录，已有借阅记录的 `due_date` 不变（C 建议） |
| 6 | 管理员代借 / 代续 | 不可以（初版约定） |
| 7 | 统计接口自定义日期范围 | 支持，8.2 `borrow-trend` 已预留 `start_date / end_date` |
| 8 | `reader_count` 口径 | 包含已停用账号 |
| 9 | 修改密码后的旧 Token | 不立即失效（初版）；Qt 端修改成功后跳转重新登录 |
| 10 | 管理员添加读者的初始密码 | 由管理员在添加读者时填写（必填，6~32 位）；初版不要求读者首次登录强制改密 |
| 11 | Token 有效期 | 24 小时（86400 秒） |
| 12 | 分页、搜索、排序规则 | 按本文档各接口的约定执行 |
| 13 | 预约功能 | 二期（P2），待 C 新增 `reservations` 等表、借还业务稳定后启用 |

> 如后续接口有变化，B 负责更新本文档并通知 A、C。

---

## 附录 A：核心数据对象与 C 数据库字段对照

| 数据对象 | 对应表 | 接口字段（即表字段） |
|---|---|---|
| 用户 UserOut | `users` + `reader_types` | user_id, username, real_name, role, reader_type_id, phone, email, status, created_at（+ 联表的 reader_type_code, reader_type_name；password_hash 永不出现在接口中） |
| 读者类型 | `reader_types` | reader_type_id, type_code, type_name, max_borrow_count, loan_days, max_renew_count |
| 分类 | `categories` | category_id, category_name, description, created_at |
| 图书 | `books` + `categories` | book_id, isbn, title, author, category_id, publisher, publish_date, price, total_stock, available_stock, description, status, created_at, updated_at（+ 联表的 category_name） |
| 借阅记录 | `borrow_records` + `books` + `users` | borrow_id, user_id, book_id, borrow_date, due_date, return_date, status, renew_count（+ 联表的 book_title、username、real_name；计算字段 overdue_days） |

**接口共用到的关键约束（由 C 在数据库层保证，B 在业务层再校验一遍）：**

- `users.username` 唯一；密码只存哈希。
- `books`：`0 <= available_stock <= total_stock`（CHECK 约束）。
- `books.isbn` 唯一且允许为空。
- `categories.category_name` 唯一；分类下有图书时不能删除。
- 历史借阅记录保留，用户/图书不做级联删除。
- 借阅创建与库存扣减、归还更新与库存增加必须在同一事务中。

## 附录 B：V2.0 相对 V1.0 的变更清单

| 编号 | 变更 | 原因 |
|---|---|---|
| 1 | 用户对象 `name` → `real_name`；`reader_type` 字符串 → `reader_type_id` + `reader_type_code` + `reader_type_name`；新增 `phone`、`email`、`created_at` | 与 C 的 `users` 表字段对齐 |
| 2 | 借阅状态 `borrowed` → `borrowing`；图书状态补充 `off_shelf` | 与 C 的枚举值对齐 |
| 3 | `/api/borrow-records/current` 与 `/history` 合并为 `/api/borrow-records/my?status=` | 统一分页，减少接口数量 |
| 4 | 新增 `GET /api/reader-types` | 前端展示借阅规则；规则不写死 |
| 5 | 新增 `GET /api/borrow-records`（管理员查询全部） | 需求中管理员需查看全部借阅记录（借阅记录管理/归还管理页面） |
| 6 | 新增 `GET /api/users/readers/{user_id}` | 修改/查看读者前需要详情 |
| 7 | 删除图书明确为"下架软删除"；`PUT /api/books/{book_id}` 支持 `status` 重新上架；修改库存按"总库存 - 已借出数量"重算可借库存 | 与库存规则一致，防止可借库存越界 |
| 8 | 借阅请求新增校验："同一读者同一本书只能有一条未归还记录"（暂定） | C 的建议，待确认 |
| 9 | 统计 `overview` 新增 `book_count`；`borrow-trend` 支持 `period=day/month` 与 `start_date/end_date`、缺数据补 0；`category` 同时返回种类数与册数；`popular-books` 支持 `limit` | 与 C 的统计口径建议对齐，方便 Qt 画图 |
| 10 | 借阅记录对象新增计算字段 `overdue_days` | 读者"我的借阅记录"页需要展示逾期天数 |
| 11 | 预约模块整体调整为**二期暂缓**，接口保留为草案 | C 明确当前阶段不建预约相关表 |
| 12 | 明确 Token 方案（JWT HS256 / 24h）、分页排序默认值、错误校验顺序、各接口涉及数据表与优先级 | 减少联调歧义 |
