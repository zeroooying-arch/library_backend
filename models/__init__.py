"""
数据库模型（SQLAlchemy ORM），与 C 提供的 5 张表一一对应：

- user.py          -> users             （已实现）
- reader_type.py   -> reader_types      （已实现）
- category.py      -> categories        （已实现）
- book.py          -> books             （已实现）
- borrow_record.py -> borrow_records    （已实现）

二期（预约功能）再新增 reservation.py -> reservations、notification.py -> notifications。

导入本包即完成已实现模型的注册（建表 / 测试时需要）。
"""
from models.reader_type import ReaderType
from models.user import User
from models.category import Category
from models.book import Book
from models.borrow_record import BorrowRecord

__all__ = ["Book", "BorrowRecord", "Category", "ReaderType", "User"]
