# 报告源文件与重建说明

本目录保存按 2026 秋季《Qt应用程序开发》课程设计报告模板重写后的报告生成脚本。生成的报告：

- `report/2024414300110-林福佳-智慧宿舍用电监测与安全提醒系统-课程设计报告.docx`
- `report/2024414300110-林福佳-智慧宿舍用电监测与安全提醒系统-课程设计报告.pdf`

## 文件

| 文件 | 说明 |
| --- | --- |
| `build_report.py` | 生成报告 DOCX（封面、目录、正文、参考资料、附录）；带目录页码参数可生成最终版 |
| `extract_toc.py` | 用 pypdf 读取草稿 PDF 书签，写出 `_build/teacher_toc_pages.json` |
| `make_architecture.py` | 生成 `report/assets/architecture_v2.png` |
| `make_gantt.py` | 生成 `docs/开发计划甘特图.xlsx` 和 `report/assets/gantt.png` |
| `_build/` | 草稿 DOCX/PDF、目录页码 JSON 等中间产物（生成时创建） |

## 依赖

- Python：python-docx、Pillow、openpyxl、pypdf（课程环境已安装的 DSH 运行时即可）
- 转换：可使用 DSH 的 `document_convert`（LibreOffice），或在装有 Microsoft Word 的电脑上另存为 PDF。
- 图片、截图和 Gantt 已提交在 `report/assets/`，一般无需重新生成。

## 重建步骤

```powershell
cd <项目根目录>

# 1) 重新生成两张图和甘特图（可选；会更新 docs/ 和 report/assets/）
python report_src/make_architecture.py
python report_src/make_gantt.py

# 2) 生成草稿 DOCX（目录页码为 00）
python report_src/build_report.py

# 3) 把草稿 DOCX 转成 PDF，另存为：
#    report_src/_build/teacher_report_draft.pdf
#    （本次使用 document_convert；Word 也可另存为 PDF）

# 4) 从草稿 PDF 提取标题页码，写入 teacher_toc_pages.json
python report_src/extract_toc.py report_src/_build/teacher_report_draft.pdf

# 5) 用提取到的页码重建最终 DOCX
python report_src/build_report.py report_src/_build/teacher_toc_pages.json

# 6) 把最终 DOCX 转为 PDF：
#    report/2024414300110-林福佳-智慧宿舍用电监测与安全提醒系统-课程设计报告.pdf
```

目录页码取自 PDF 书签：封面为 PDF 第 1 页（无页码），正文节从目录页开始显示“第 1 页”，因此书签的 0 起始页索引等于页脚显示的页码。

## 注意

- `build_report.py` 的 Git 提交数通过当前仓库 `git rev-list --count HEAD` 动态读取；若先建报告、后补提交，正文中的数字会落后于实际仓库。
- 报告中的测试数据、截图、Git 提交摘要必须来自真实项目和本次运行结果；请不要修改为未发生的测试结果。
- 教师指导材料不复制到仓库；原文见老师发送的 `2026秋季 Qt课程设计材料.zip`。
