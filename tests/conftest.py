"""
pytest 公共配置：所有测试统一使用 SQLite 文件库（tests/test.db）。

为什么固定用 SQLite：
- Python 自带 sqlite3，无需安装、无需启动 MySQL 服务，测试可重复、可隔离；
- 测试每个用例前都会删表重建（drop_all + create_all），所以禁止连接 MySQL，
  避免误删正式库（library）和测试库的数据；本文件末尾有强制检查。

必须在导入 config / database / main 之前完成本文件的设置（pytest 会先加载 conftest.py）。
"""
import os
from pathlib import Path

# config.py 里的 DATABASE_URL / JWT_SECRET_KEY 是必填项（没有默认值）。
# 这里在导入 config 之前强制指定测试用 SQLite 文件和测试密钥
# （直接赋值而不是 setdefault：环境变量优先级高于 .env，确保测试永远不连 MySQL）。
TEST_DB_PATH = Path(__file__).parent / "test.db"
os.environ["DATABASE_URL"] = f"sqlite:///{TEST_DB_PATH.as_posix()}"

# 2. 设置测试专用 JWT 密钥
os.environ["JWT_SECRET_KEY"] = "test-secret-key"

# 3. 在环境变量设置完成后，再导入项目配置和数据库模块
from config import settings


# 4. 再次检查数据库类型，防止配置意外变化
if not settings.DATABASE_URL.startswith("sqlite:///"):
    raise RuntimeError(
        "pytest 安全检查失败：自动化测试必须使用 SQLite，禁止连接 MySQL！"
    )
