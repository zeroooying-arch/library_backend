"""
读者类型规则查询（接口文档 2.4）。借阅规则统一从 reader_types 表读取，不在代码里写死。

已实现功能：
- list_reader_types：查询全部读者类型及借阅规则（按 reader_type_id 升序）
"""
from sqlalchemy import select
from sqlalchemy.orm import Session

from models.reader_type import ReaderType
from schemas.reader_type import ReaderTypeOut


def list_reader_types(db: Session) -> list[ReaderTypeOut]:
    """查询全部读者类型规则，按 reader_type_id 升序。"""
    rows = db.scalars(select(ReaderType).order_by(ReaderType.reader_type_id.asc())).all()
    return [
        ReaderTypeOut(
            reader_type_id=row.reader_type_id,
            type_code=row.type_code,
            type_name=row.type_name,
            max_borrow_count=row.max_borrow_count,
            loan_days=row.loan_days,
            max_renew_count=row.max_renew_count,
        )
        for row in rows
    ]
