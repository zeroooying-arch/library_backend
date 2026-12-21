"""
books 图书信息表模型。

字段：book_id, isbn, title, author, category_id(FK), publisher,
     publish_date, price, total_stock, available_stock, description,
     status(active/off_shelf), created_at, updated_at
约束：0 <= available_stock <= total_stock
"""
