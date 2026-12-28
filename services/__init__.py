"""
业务逻辑层。路由只负责参数解析与权限判断，核心业务（含事务）放在 services：

- auth_service.py        登录校验、密码哈希、JWT 生成与解析、鉴权依赖（已实现，B）
- reader_type_service.py 读者类型规则查询                        （已实现，B）
- category_service.py    分类管理                                （已实现，B）
- book_service.py        图书管理、库存校验                      （已实现，B）
- borrow_service.py      借阅/归还/续借/逾期（重点：事务与库存一致性）（已实现，B）
- user_service.py        读者管理                                （已实现，C）
- stats_service.py       统计查询                                （已实现，C）
- reservation_service.py 预约                                    （二期）

每个文件开头的 docstring 都列出了该文件已实现的功能清单。
"""
