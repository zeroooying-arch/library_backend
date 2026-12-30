# 图书馆管理系统 Qt 客户端

课程项目“图书馆管理系统”的 Qt 6 Widgets 前端，对应分工 A。

客户端通过 HTTP/JSON 调用 FastAPI 后端，**不直接连接 MySQL**。默认后端地址为 `http://127.0.0.1:8000`，接口约定见仓库中的 `docs/API接口文档.md` 和 B 提供的 Swagger `/docs`。

## 目录结构

```
qt-client/
├── CMakeLists.txt
├── main.cpp
├── assets/                   # 登录封面与顶部导航背景图
├── dialogchrome.h            # 弹窗统一头部、内容区和底部按钮栏
├── statustagdelegate.h       # 表格状态标签绘制
├── emptytablehelper.h        # 表格空状态提示
├── chartwidget.h/.cpp        # 统计页 QPainter 柱状图/横向条形图
├── mainwindow.h/.cpp/.ui     # 登录页
├── apiclient.h/.cpp          # QNetworkAccessManager 网络层、Token 与会话
├── profiledialog.h/.cpp      # 个人中心、读者类型规则、修改密码
├── readerwindow.h/.cpp       # 读者端主窗口（页签容器）
├── adminwindow.h/.cpp        # 管理员端主窗口（页签容器）
├── bookbrowsepage.h/.cpp     # 读者：图书浏览、搜索、筛选、分页
├── bookdetaildialog.h/.cpp   # 读者：图书详情、借阅
├── myborrowpage.h/.cpp       # 读者：我的借阅、续借、到期提醒
├── myoverduepage.h/.cpp      # 读者：我的逾期
├── bookmanagepage.h/.cpp     # 管理员：图书管理
├── bookeditdialog.h/.cpp     # 管理员：新增/编辑图书
├── categorymanagepage.h/.cpp # 管理员：分类管理
├── borrowmanagepage.h/.cpp   # 管理员：借阅记录、归还
├── overduemanagepage.h/.cpp  # 管理员：逾期管理、归还
├── readermanagepage.h/.cpp   # 管理员：读者管理
├── readeditdialog.h/.cpp     # 管理员：新增/编辑读者
├── statisticspage.h/.cpp     # 管理员：统计概览、趋势、分类与排行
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
- 界面统一风格：白底、深蓝主色与墨绿点缀；登录页和读者端/管理员端使用图片背景；弹窗统一标题、内容卡片与底部操作栏；表格统一状态标签与空状态提示；
- 会话过期统一处理：任一接口返回 401 时关闭当前弹窗、清理 Token、返回登录页并保留用户名；重新登录后自动刷新当前角色数据；
- 个人中心（读者与管理员共用）：查看账号资料、角色、读者类型与借阅规则；修改密码（客户端校验 + 后端校验），成功后提示并自动返回登录页；
- 读者端：
  - 图书浏览、按书名/作者/ISBN/出版社搜索、分类筛选、重置、分页；
  - 图书详情；
  - 借阅图书，借阅成功后刷新库存；
  - 我的借阅列表（当前借阅/历史借阅/全部记录）；
  - 我的借阅顶部显示到期提醒：到期前 3 天提示“还有 N 天到期/今天到期”并黄色标记，逾期提示逾期天数并红色标记；借阅行对应高亮应还日期和状态，逾期时禁用续借；
  - 续借，显示应还日期与续借次数，超限/逾期等错误提示；
  - “归还”按钮仅提示读者携带图书到管理员处确认归还，不改变借阅状态；
  - 我的逾期：查看已超过应还日期且尚未归还的借阅记录和逾期天数；存在逾期时不能继续借阅或续借。
- 管理员端：
  - 图书管理：列表、搜索、分类/状态筛选、分页；
  - 新增图书、编辑图书；
  - 上架/下架；
  - 分类管理：列表、新增、编辑、删除（有图书的分类由后端拒绝删除）；
  - 借阅管理：全部借阅记录、按读者/书名/状态搜索筛选、分页；
  - 归还确认，归还成功后刷新借阅记录并恢复图书可借库存；
  - 逾期管理：查看全部逾期未还记录、按读者/书名搜索、分页；可在逾期页直接归还，归还后刷新逾期、借阅和图书库存；
  - 读者管理：列表、按账号/姓名搜索、读者类型/状态筛选、分页；
  - 新增读者、编辑读者资料与读者类型；
  - 停用/启用读者（停用前确认，停用后不能登录和借阅）；
  - 重置读者密码（在校验两次新密码后提交，并显示重置结果）；
  - 统计概览：图书种类、馆藏总册数、当前可借、当前借阅中、读者总人数、当前逾期记录六项指标；借阅趋势（按日 30 天/按月 12 个月切换）；分类统计；热门图书前 10 名。趋势为借阅/归还双系列柱状图，分类为馆藏册数横向条形图，热门图书为借阅次数横向排行条；页面支持纵向滚动，图表无数据时显示提示。

### 尚未完成（后续迭代）

- 预约（P2）；
- 统计学中的 overview/borrow-trend 两个接口在 B 当前代码中使用 MySQL 8 SQL（`CURRENT_DATE()`、`DATE_FORMAT`），在 B 的 SQLite 测试环境返回 500；需在 MySQL 8 环境做最终复验。

## 测试说明

- **本地模拟后端**：开发阶段完成了接口测试和界面测试，覆盖登录、图书、借阅、我的借阅、管理员图书/分类、管理员借阅记录与归还、读者管理、个人中心与修改密码、读者/管理员逾期列表与逾期归还、管理员统计（概览、趋势、分类、热门排行）等流程；统计页图表已用模拟后端验证双系列柱状图、分类/热门横向条形图和空数据提示；到期提醒已用 B SQLite 后端验证“到期前 3 天”为黄色、“已逾期”为红色，并在逾期时禁用续借。
- **B 的正式 FastAPI 后端**：已基于 main 提交 `28da9998dc6e` 在 SQLite 测试库上完成联调。A 的集成检查脚本 55 项检查通过；B 自带的 40 个 pytest 用例通过。统计 overview/borrow-trend 因 B 的 MySQL 8 SQL 在 SQLite 下报错而返回 500（`CURRENT_DATE()` 语法错误、缺少 `DATE_FORMAT`），分类统计与热门排行正常；其余认证、分类、图书、借阅、续借、归还、逾期、读者管理接口均正常。界面已使用 B 正式后端验证读者登录、图书浏览与借阅、我的借阅、我的逾期、个人中心、管理员图书/借阅/归还、读者管理、逾期管理；管理员图书浏览和读者管理的分页在 B 不返回 `total_pages` 时按 `total` 计算总页数。
- **上传范围**：本仓库只提交 Qt 客户端源码与界面图片资源；本地 mock、集成测试脚本和 B 的测试副本未包含在内。

## 设计要点

- 网络请求全部使用 `QNetworkAccessManager` 异步发送，界面不阻塞；
- 业务规则（借阅上限、借期、续借次数、逾期、库存约束等）由后端判定，客户端只负责展示和提交；
- 图书、分类、借阅记录等页面在新增/修改/删除/借阅/续借/归还后刷新关联数据；
- 登录窗口和角色窗口按 session 复用；退出登录时清除 Token 和用户信息；
- `ApiClient::watchAuth` 在收到 401 时统一发出 `sessionExpired` 信号，页面层的 401 分支只负责静默结束当前请求，避免重复提示；重新登录时若角色窗口已存在则调用其 `reloadData()` 重新加载业务数据；
- 个人中心通过 `/api/auth/me` 与 `/api/reader-types` 刷新资料和规则；修改密码成功后主动清理会话并返回登录页，用户名保留、密码清空。
- 读者管理页通过 `/api/users/readers` 系列接口完成查询、新增、编辑、状态切换和重置密码；读者类型的选择来自 `/api/reader-types`，借阅上限/期限/续借规则由后端按读者类型计算并返回，客户端不重复实现规则。新增读者成功后保留初始密码提示，重置密码成功后显示新密码，状态切换完成后刷新列表。
- 逾期页分别使用读者接口 `/api/overdue/my`（不分页）和管理员接口 `/api/overdue`（关键词、分页）；逾期天数、逾期判定及逾期禁止借阅/续借均由后端返回，客户端只展示。管理员在逾期页归还后同时刷新逾期列表、借阅记录和图书管理库存，避免跨页数据陈旧。
- 统计页并发请求 `/api/statistics/overview`、`/borrow-trend`、`/category`、`/popular-books`；库存、人数、逾期、借阅趋势、分类聚合和排行口径均由后端计算（overview 的可借库存只统计上架图书），客户端只展示并按日/按月切换趋势；四个请求全部结束后统一恢复控件，401 时静默返回登录页。
- 统计图表由 `chartwidget.h/.cpp` 的 `VerticalBarChart`/`HorizontalBarChart` 使用 QPainter 自绘，不依赖 Qt Charts；趋势图按可用宽度抽稀 X 轴标签并优先保留最后一个刻度，无数据时显示“暂无借阅趋势数据”。
- 读者到期提醒由 `myborrowpage.cpp` 用 `QDate` 本地计算 `daysLeft`，`updateDueReminder()` 汇总即将到期/逾期记录，`setDueReminderText()` 在 calm/soon/overdue 三种配色间切换；`statustagdelegate.h` 支持「即将到期」黄色标签，逾期时续借按钮禁用。
- B 的分页响应字段为 `items/total/page/page_size`，不返回 `total_pages`；图书浏览和读者管理页在缺失该字段时用 `total` 与 `page_size` 计算总页数，其他列表页亦做了 0/缺省保护。
- 界面图片通过 Qt 资源文件打包（资源前缀 `/assets`），登录页使用 `booknest_cover.png`，主窗口顶部使用 `booknest_nav_banner.png`；弹窗、状态标签和空表格提示分别通过 `dialogchrome.h`、`statustagdelegate.h`、`emptytablehelper.h` 统一实现。
