---
title: Lance：面向 AI 的列式数据格式
type: concept
status: seed
tags: [Lance, Parquet, Lakehouse, Vector Search, Multimodal, Columnar Format]
created: 2026-12-24
updated: 2026-12-24
source: 由湖仓话题讨论整理，结合 Lance 公开文档
---

# Lance：面向 AI 的列式数据格式

## 一句话理解

Lance 是 LanceDB 团队开源的**面向 AI/多模态数据的列式数据格式**。它和 Parquet 同属"列存文件格式"，但针对 Parquet 不擅长的三件事做了增强：**单条样本的随机读取、内置向量/标量索引、以及自带版本的数据集语义**。

## 为什么 Parquet 不够

Parquet 是为"批量扫描"设计的：数据按 row group 切块，读取单元是整块，压缩也是按块做的。这在 BI 报表场景是最优解，但训练时是另一个访问模式：

- **随机取样本会放大读**：想读第 1000 行，通常要解压它所在的整块；DataLoader 每步随机抽样本，读放大可能是几十倍。
- **索引无处安放**：向量检索要么外置一个向量库（多一套系统、多一份同步），要么每次全表扫（不可接受）。
- **没有版本**：文件级格式不知道"这一批文件是哪个版本"，只能靠上层 catalog 补。

`背景补充`：Parquet 也有 page index、谓词下推、列裁剪，能缓解但不能消除随机读放大——它是优化批量访问，不是为单行访问设计。Lance 是从格式层就把随机访问当一等公民。

## Parquet 与 Lance 的对比

| 维度 | Parquet | Lance |
|---|---|---|
| 设计目标 | 批量扫描 + 高压缩 | 随机取样本 + 多模态列 |
| 随机读 | 弱，按 row group 整块解压 | 强，单行可寻址 |
| 内置索引 | 无，靠外部系统 | 向量索引 + 标量索引 |
| 版本语义 | 无，靠表格式补 | dataset manifest 自带 |
| 生态 | 最广，几乎全兼容 | 较新，Ray / Pandas / PyTorch 友好 |

## 三个设计取向

**1. 列存，但优先随机访问**
每列独立组织，并维护偏移信息，单行单列可以直接定位。读取代价从"整块解压"变成"读需要的字节"。

**2. 把索引放进格式本身**
向量索引（IVF_PQ 等，也支持 HNSW 类）与标量索引和数据文件放在同一份 dataset 里。真正的价值不是"更快"，而是**索引和数据不会不同步**：不需要在"向量库"和"数据湖"之间维护两条更新链路。

**3. 自带版本语义**
一次写入产生一个新版本（manifest 记录这一版由哪些 fragment 组成），旧版本仍可读；删除通常写墓碑而不是重写文件。这让"训练可复现"和"回滚"变成格式能力，而不是流程纪律。

`背景补充`：Lance 基于 Arrow 的内存布局，配套生态（LanceDB、与 Ray/Pandas 的集成）能减少序列化开销。具体兼容矩阵以官方文档为准。

## 层次定位：它和 Iceberg 不是同一层

这是最容易混淆的一点：

| 层 | 负责 | 代表 |
|---|---|---|
| 表格式（table format） | 哪些文件构成表的哪个版本、事务、快照 | Iceberg、Delta、Hudi、Paimon |
| 文件格式（file format） | 文件内部怎么排布字节、怎么编码压缩 | Parquet、ORC、**Lance** |
| 数据集版本 | 版本 + 索引 + 文件清单一体 | **Lance**（自带） |

Iceberg 是**表格式**，底层文件通常是 Parquet；Lance 既定义了**文件格式**，也定义了**数据集版本**，还额外承载索引。所以"Lance vs Iceberg"不是同类竞争，两者可以组合。

**【我的推断】** 在多模态湖仓里，合理分工是：**Iceberg 管结构化/分析型表**（会话、帧、标注、标签这类要 join 与 ACID 更新的元数据表），**Lance 管多模态与向量表**（embedding 列 + 向量索引 + 随机访问友好的样本表）。Lance 文件能否被 Iceberg 直接纳管，取决于版本与连接器支持，需要按官方文档确认，不要假设。

## 适用与不适用

| 适合 | 不适合 |
|---|---|
| 训练样本表：随机、高吞吐读取，且带图片/点云引用 | 纯 BI 聚合报表（Parquet + Iceberg 生态更成熟） |
| 需要"向量检索 + 标量过滤"同表完成的场景 | 毫秒级高并发点查（走 OLTP / KV） |
| 需要版本化、可回溯的数据集 | 极简的"一次性写、全量扫"离线任务 |
| Ray / Pandas / PyTorch 为主的 Python 数据栈 | 强依赖某引擎私有格式的既有链路 |

## 我的理解与开放问题

- **Lance 真正的卖点是"索引与数据同版本"**，不是某个索引算法更快。只要索引和数据分属两个系统，"数据更新了但索引没更新"就一定会发生一次。
- **随机访问的收益要看访问模式**：顺序扫描为主的任务，Lance 相对 Parquet 没有明显优势，甚至因为生态较新而更麻烦。
- 待确认：写入并发与冲突解决机制、超大规模下的元数据开销、与 Spark/Trino 等非 Python 引擎的成熟度、频繁删除后索引与墓碑的整理策略。

## Related

- [湖仓（Lakehouse）：在对象存储上补一层表语义](./lakehouse.md) — Lance 在湖仓里的位置
- [用 200 行实现一个 Mini Lance](./mini-lance.md) — 亲手实现列存、随机读、版本、索引
- [卓驭 ZLake：万物皆表的多模态数据湖仓](../autonomous-driving/zlake-multimodal-lakehouse.md) — Lance 与 Iceberg 并存的真实案例

## References

- [Lance 文档](https://lancedb.github.io/lance/)
- [LanceDB](https://lancedb.com/)
- [Apache Parquet](https://parquet.apache.org/)
