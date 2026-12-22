"""
与 C 的建表 SQL 对齐的字段类型。

C 的 MySQL 表里：
- 主键、外键：BIGINT UNSIGNED
- 计数类字段（数量、天数、次数）：INT UNSIGNED

用 with_variant 让同一列在不同数据库上使用不同类型：
- MySQL 上：真正的 BIGINT UNSIGNED / INT UNSIGNED（与真实表一致）；
- SQLite（测试用）上：退化为 INTEGER——SQLite 只有 INTEGER PRIMARY KEY 才能自增，
  直接用 BIGINT 会导致插入时无法自动生成主键。

以后新建其他模型（books、borrow_records 等）都从本文件导入这两个类型。
"""
from sqlalchemy import BigInteger, Integer
from sqlalchemy.dialects import mysql

# 主键 / 外键：MySQL 下为 BIGINT UNSIGNED
BigIntUnsigned = (
    BigInteger()
    .with_variant(mysql.BIGINT(unsigned=True), "mysql")
    .with_variant(Integer, "sqlite")
)

# 数量 / 天数 / 次数：MySQL 下为 INT UNSIGNED
IntUnsigned = Integer().with_variant(mysql.INTEGER(unsigned=True), "mysql")
