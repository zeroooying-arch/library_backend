"""
业务逻辑层。路由只负责参数解析与权限判断，核心业务（含事务）放在 services：

- auth_service.py      登录校验、密码哈希、JWT 生成与解析
- user_service.py      读者管理（C 负责）
- category_service.py  分类管理
- book_service.py      图书管理、库存校验
- borrow_service.py    借阅/归还/续借/逾期（重点：事务与库存一致性）
- reservation_service.py 预约（二期）
- stats_service.py     统计查询（C 负责）
"""
