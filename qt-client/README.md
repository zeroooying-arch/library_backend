# 图书馆管理系统 Qt 客户端

课程项目“图书馆管理系统”的 Qt 6 Widgets 前端，对应分工 A。

客户端通过 HTTP/JSON 调用 FastAPI 后端，**不直接连接 MySQL**。默认后端地址为 `http://127.0.0.1:8000`，接口约定见仓库中的 `docs/API接口文档.md` 和 B 提供的 Swagger `/docs`。

## 目录结构

```
qt-client/
├── CMakeLists.txt
├── main.cpp
├── mainwindow.h/.cpp/.ui     # 登录页
├── apiclient.h/.cpp          # QNetworkAccessManager 网络层、Token 与会话
├── profiledialog.h/.cpp      # 个人中心、读者类型规则、修改密码
├── readerwindow.h/.cpp       # 读者端主窗口（页签容器）
├── adminwindow.h/.cpp        # 管理员端主窗口（页签容器）
├── bookbrowsepage.h/.cpp     # 读者：图书浏览、搜索、筛选、分页
├── bookdetaildialog.h/.cpp   # 读者：图书详情、借阅
├── myborrowpage.h/.cpp       # 读者：我的借阅、续借
├── bookmanagepage.h/.cpp     # 管理员：图书管理
├── bookeditdialog.h/.cpp     # 管理员：新增/编辑图书
├── categorymanagepage.h/.cpp # 管理员：分类管理
├── borrowmanagepage.h/.cpp   # 管理员：借阅记录、归还
├── readermanagepage.h/.cpp   # 管理员：读者管理
├── readeditdialog.h/.cpp     # 管理员：新增/编辑读者
└── README.md
```

## 运行环境

- Qt 6.5 及以上（开发使用 Qt 6.9.3 MinGW 64-bit）
- MinGW 13.1.0 64-bit（或与本机 Qt 匹配的编译器）
- CMake 3.19+
- Ninja（使用 Qt Creator 的 CMake 套件时可自动使用）

## 构建与运行

### 使用 Qt Creator

1. 启动 FastAPI 后端（默认监听 `127.0.0.1:8000`）。
2. 用 Qt Creator 打开本目录的 `CMakeLists.txt`。
3. 选择 Qt 6 + MinGW 套件，构建并运行。
4. 使用后端提供的账号登录；读者登录后进入读者端，管理员登录后进入管理员端。

### 命令行

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_PREFIX_PATH="C:/Qt/6.9.3/mingw_64"
cmake --build build
./build/LibraryClient.exe
```

（按本机 Qt 安装位置调整 `CMAKE_PREFIX_PATH`。）

## 后端地址与联调

默认地址在 `apiclient.cpp` 的 `ApiClient` 构造函数中：

```cpp
m_baseUrl(QStringLiteral("http://127.0.0.1:8000"))
```

如果后端换了主机或端口，可以修改这里，或在启动后调用 `ApiClient::setBaseUrl(...)`。

接口统一返回 `{ code, message, data }`，登录成功后使用 `Authorization: Bearer <token>`。客户端已处理主要错误分支：网络不可达、401 未登录、403 无权限、404 不存在、400 业务校验失败。Token 失效（HTTP 401）时由 `ApiClient` 统一清理会话并通知主窗口返回登录页，其他页面不会重复弹出错误提示。

## 当前已完成功能

- 登录、按角色进入读者端/管理员端、退出登录；
- 会话过期统一处理：任一接口返回 401 时关闭当前弹窗、清理 Token、返回登录页并保留用户名；重新登录后自动刷新当前角色数据；
- 个人中心（读者与管理员共用）：查看账号资料、角色、读者类型与借阅规则；修改密码（客户端校验 + 后端校验），成功后提示并自动返回登录页；
- 读者端：
  - 图书浏览、按书名/作者/ISBN/出版社搜索、分类筛选、重置、分页；
  - 图书详情；
  - 借阅图书，借阅成功后刷新库存；
  - 我的借阅列表（当前借阅/历史借阅/全部记录）；
  - 续借，显示应还日期与续借次数，超限/逾期等错误提示。
- 管理员端：
  - 图书管理：列表、搜索、分类/状态筛选、分页；
  - 新增图书、编辑图书；
  - 上架/下架；
  - 分类管理：列表、新增、编辑、删除（有图书的分类由后端拒绝删除）；
  - 借阅管理：全部借阅记录、按读者/书名/状态搜索筛选、分页；
  - 归还确认，归还成功后刷新借阅记录并恢复图书可借库存；
  - 读者管理：列表、按账号/姓名搜索、读者类型/状态筛选、分页；
  - 新增读者、编辑读者资料与读者类型；
  - 停用/启用读者（停用前确认，停用后不能登录和借阅）；
  - 重置读者密码（在校验两次新密码后提交，并显示重置结果）。

### 尚未完成（后续迭代）

- 管理员端逾期列表、统计页面；
- 预约（P2）；
- 与 B 的正式 FastAPI 后端做完整联调，替换开发期的本地 mock。

## 测试说明

开发阶段在本地模拟后端上完成了接口测试和界面测试，覆盖登录、图书、借阅、我的借阅、管理员图书/分类、管理员借阅记录与归还、读者管理、个人中心与修改密码等流程。**本仓库只提交 Qt 客户端源码**；本地 mock 与接口测试脚本未包含在内。B 的正式后端完成后，需要按实际返回结构再联调一次。

## 设计要点

- 网络请求全部使用 `QNetworkAccessManager` 异步发送，界面不阻塞；
- 业务规则（借阅上限、借期、续借次数、逾期、库存约束等）由后端判定，客户端只负责展示和提交；
- 图书、分类、借阅记录等页面在新增/修改/删除/借阅/续借/归还后刷新关联数据；
- 登录窗口和角色窗口按 session 复用；退出登录时清除 Token 和用户信息；
- `ApiClient::watchAuth` 在收到 401 时统一发出 `sessionExpired` 信号，页面层的 401 分支只负责静默结束当前请求，避免重复提示；重新登录时若角色窗口已存在则调用其 `reloadData()` 重新加载业务数据；
- 个人中心通过 `/api/auth/me` 与 `/api/reader-types` 刷新资料和规则；修改密码成功后主动清理会话并返回登录页，用户名保留、密码清空。
- 读者管理页通过 `/api/users/readers` 系列接口完成查询、新增、编辑、状态切换和重置密码；读者类型的选择来自 `/api/reader-types`，借阅上限/期限/续借规则由后端按读者类型计算并返回，客户端不重复实现规则。新增读者成功后保留初始密码提示，重置密码成功后显示新密码，状态切换完成后刷新列表。
