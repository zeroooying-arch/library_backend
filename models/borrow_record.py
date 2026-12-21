"""
borrow_records 借阅记录表模型。

字段：borrow_id, user_id(FK), book_id(FK), borrow_date, due_date,
     return_date, status(borrowing/returned), renew_count, created_at, updated_at
说明：逾期不单独存状态，按 status='borrowing' AND due_date < CURRENT_DATE 计算。
"""
