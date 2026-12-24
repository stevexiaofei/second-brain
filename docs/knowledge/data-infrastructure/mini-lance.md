---
title: 用 200 行实现一个 Mini Lance
type: experience
status: growing
tags: [Lance, Columnar Storage, Vector Index, Time Travel, Python]
created: 2026-12-24
updated: 2026-12-24
source: 个人实现与运行记录
---

# 用 200 行实现一个 Mini Lance

## Goal

读文档理解不了"列存 / 随机访问 / 版本 / 索引"到底怎么落地，于是用一个零依赖的单文件把它们实现一遍，并让**读取字节数**可度量。代码：[mini_lance.py](../../../scripts/mini-lance/mini_lance.py)。

## Environment

- Python 3，只用标准库（`json` / `os` / `struct` / `shutil`）
- 运行：`cd scripts/mini-lance && python3 mini_lance.py`
- 生成目录 `_mini_lance/`（已在 `.gitignore` 中忽略）

## 存储布局

```text
_mini_lance/
  _latest                 # 当前版本号
  versions/1.json         # manifest：这一版由哪些 fragment 组成
  versions/2.json         # append 只新增 fragment，旧文件一个都不改
  data/f0/id.bin  id.idx  # 第 i 行的字节区间 = (idx[i], idx[i+1])
  data/f0/tag.bin tag.idx
  data/f0/vec.bin vec.idx
```

## 四个机制与代码位置

| 机制 | 设计 | 代码 |
|---|---|---|
| 列存 | 每列独立 `.bin` + 一个 offset 索引 | `_write_column` |
| 随机访问 | 先读 offset 表，再 `seek` 到目标行 | `_read_cells` |
| 版本 | manifest 记录 fragment 列表；写入只追加 | `append` / `_commit` / `open(version=)` |
| 向量索引 | 极简 k-means 分桶（IVF），查询只扫最近桶 | `_build_ivf` / `vector_search` |
| 删除 | 只写墓碑行号，不重写数据 | `delete` |

## 运行输出（实测）

```text
[版本] 写入两批 -> v1, v2；当前历史 [0, 1, 2]
[版本] v2 的 fragment 数 = 2（v1 只有 1 个，旧文件没被重写）

[列裁剪] 只读 tag 列 : {'index': 88, 'data': 105} 总字节 193
[列裁剪] 读全部三列 : {'index': 264, 'data': 465} 总字节 729

[随机读] rowid=7 = {'id': 8, 'tag': '隧道', 'vec': (0.98, 0.02, 0.1, 0.0)} | 本次读取 {'index': 120, 'data': 46}

[向量检索] 带 IVF(nprobe=1) 扫描 5/9 行 -> ['夜间-城市', '雨天-城市', '夜间-高速']
[向量检索] 暴力扫描 9/9 行          -> 同上

[删除] 写入墓碑 -> v3，deleted=[2, 4]
[删除] 最新版本可见 id： [1, 2, 4, 6, 7, 8, 9]
[删除] 回看 v2 仍可见 id： [1, 2, 3, 4, 5, 6, 7, 8, 9]
```

## 怎么读这些数字

- **193 vs 729**：只读 `tag` 时 `id.bin`、`vec.bin` 根本没被打开。列裁剪的收益来自"少读文件"，不是什么压缩算法。
- **data 46 字节**：8（int64）+ 6（"隧道" utf-8）+ 32（4 × float64），正好一行。这就是随机访问的全部秘密——**代价与行的宽度成正比，与表的大小无关**。
- **index 120 字节**：offset 表被整份读了。真实实现按页预读并缓存，这里为了方便统计而整份读，所以小数据集上索引开销显得偏高。
- **扫描 5/9**：`nprobe=1` 只查最近的 1 个聚类桶，结果与暴力一致；`nprobe` 越小越快，召回越低。
- **deleted=[2, 4]**：删的是 id 3 和 5，墓碑记的是**行号**。数据文件零改动，只是 `versions/3.json` 多了一个数组。

## 踩过的两个坑

1. **`append` 后没重建 `rowmap`**：manifest 更新了，但内存里的"全局行号 → (fragment, 局部行号)"映射还是旧的，读取直接 `IndexError`。教训：**manifest 是唯一真相，任何内存结构都必须由它重建**，不能增量打补丁。
2. **`stats` 传了空 dict**：函数里 `stats = {} if stats is None else stats` 会保留调用方的空字典，但后续直接 `stats["index"] += ...` 会 KeyError；如果改用"空就替换"又会让调用方拿到 0。最终用 `setdefault` 解决——统计器的引用语义要一开始就想清楚。

## 一行实验清单

改一处、跑一次，机制立刻可见：

| 实验 | 做法 | 预期 |
|---|---|---|
| 验证随机读价值 | 把 `_read_cells` 里的 `seek` 改成正序 `read()` 整列 | `data` 字节从 46 跳到整列长度 |
| 验证索引取舍 | `nprobe` 从 1 改成 2 | 扫描行数上升，召回可能上升 |
| 验证"索引必须随版本更新" | `append` 里不调用 `_rebuild_index` | 新写入的行永远搜不到（真实系统里这是最隐蔽的 bug） |
| 验证删除只是元数据 | 删除后看 `versions/3.json` | 只有 `deleted` 变了，`data/` 未被触碰 |
| 验证版本隔离 | `MiniLance.open(path, version=2)` | 已删除的行仍然存在 |

## 结构与真实 Lance 的差距

1. 没有压缩与 page 级编码（真实有 Flat/List/Struct encoder + 压缩 + page 统计）；
2. 索引每次全量重建（真实是增量写 index segment）；
3. 没有 manifest 的并发提交协议（真实用版本号做乐观并发）；
4. 删除行号塞在 manifest 里（真实是独立 deletion file）；
5. 读出来是 Python dict（真实零拷贝交给 Arrow / PyTorch）；
6. 没有 filter 下推（真实会把谓词推到扫描层跳过 row group）。

## Lessons Learned

- **列存的核心不是"按列存"，而是"按列存之后能只读需要的列"**；没有 offset 索引，列存只是换了个文件布局。
- **随机访问的性能由访问粒度决定**，而不是由文件数量决定；验证方式只有一种：数实际读了多少字节。
- **版本化存储的不变量是"元数据先行"**：先写数据、再提交 manifest；任何内存结构都必须能从 manifest 重建。
- 一个功能是否真的实现，看它有没有可度量的反例——比如"删掉索引重建，新数据就搜不到"。能构造出反例，才算理解了它。

## Related

- [Lance：面向 AI 的列式数据格式](./lance.md) — 本文对应的概念笔记
- [湖仓（Lakehouse）：在对象存储上补一层表语义](./lakehouse.md) — 版本与表抽象的上层语境
- [Git on NFS 的性能问题](../engineering/git-on-nfs.md) — 同为"小 IO 与元数据成本"的工程记录
