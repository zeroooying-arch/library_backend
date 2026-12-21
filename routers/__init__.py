"""
API 路由（各模块一个文件），在 main.py 中统一注册：

- auth.py        -> /api/auth/*            登录、当前用户、修改密码
- users.py       -> /api/reader-types、/api/users/readers/*  读者类型 + 读者管理（C 负责）
- categories.py  -> /api/categories        分类管理
- books.py       -> /api/books             图书管理
- borrow.py      -> /api/borrow-records、/api/overdue  借阅、归还、续借、逾期
- reservation.py -> /api/reservations      预约（二期，暂缓）
- stats.py       -> /api/statistics        统计（C 负责）
"""
