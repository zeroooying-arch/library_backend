"""
pytest 公共配置：决定测试用哪个数据库。

优先级：
1. .env（或环境变量）里配置了 TEST_DATABASE_URL —— 用专门的 MySQL 测试库（如 library_test）；
2. 没有配置时退回 SQLite 文件库（Python 自带 sqlite3，无需安装任何东西）。

为什么要有安全检查：
测试每个用例前都会删除并重建数据表（drop_all + create_all）。如果误连了正式的
library 库，C 建好的表和初始化数据会被清空，所以库名不以 _test 结尾时直接报错拒绝运行。

必须在导入 database / main 之前完成本文件的设置（pytest 会先加载 conftest.py）。
"""
import os

# config.py 里的 DATABASE_URL / JWT_SECRET_KEY 是必填项（没有默认值）。
# 这里在导入 config 之前先用 setdefault 给测试兜底：
# - 没配 .env、没设环境变量时，测试用 SQLite + 测试密钥也能跑；
# - setdefault 不会覆盖已有的环境变量；由于环境变量优先级高于 .env，
#   即使 .env 里配了正式库，测试也只会连 SQLite 或 TEST_DATABASE_URL 指定的测试库。
os.environ.setdefault("DATABASE_URL", "sqlite:///./tests/test_auth.db")
os.environ.setdefault("JWT_SECRET_KEY", "test-secret-key")

from config import settings  # noqa: E402


def _check_test_db_name(url: str) -> None:
    """测试库名必须以 _test 结尾，防止测试误删正式库。"""
    db_name = url.rsplit("/", 1)[-1].split("?")[0]
    if not db_name.endswith("_test"):
        raise RuntimeError(
            f"TEST_DATABASE_URL 指向的库名是 {db_name!r}，不是以 _test 结尾的测试库。\n"
            "测试会删表重建，已拒绝在正式库上运行！请把库名改成 library_test 这类测试库。"
        )


if settings.TEST_DATABASE_URL:
    _check_test_db_name(settings.TEST_DATABASE_URL)
    settings.DATABASE_URL = settings.TEST_DATABASE_URL  # 让 database.py 连到测试库
    print(f"\n[测试数据库] MySQL 测试库: {settings.TEST_DATABASE_URL}")
else:
    os.makedirs("tests", exist_ok=True)
    settings.DATABASE_URL = "sqlite:///./tests/test_auth.db"
    print("\n[测试数据库] 未配置 TEST_DATABASE_URL，使用 SQLite 文件库 tests/test_auth.db")
