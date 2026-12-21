"""
借阅与逾期路由：

- POST /api/borrow-records                     借阅
- GET  /api/borrow-records/my                  我的借阅记录
- GET  /api/borrow-records                     管理员查询全部借阅记录
- POST /api/borrow-records/{borrow_id}/return  归还确认（管理员）
- POST /api/borrow-records/{borrow_id}/renew   续借（读者本人）
- GET  /api/overdue/my                         我的逾期记录
- GET  /api/overdue                            管理员查询全部逾期记录
"""
