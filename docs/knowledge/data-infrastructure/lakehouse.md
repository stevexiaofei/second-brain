---
title: 湖仓（Lakehouse）：在对象存储上补一层表语义
type: concept
status: growing
tags: [Lakehouse, Data Lake, Data Warehouse, Open Table Format, Iceberg, Data Architecture]
created: 2026-12-24
updated: 2026-12-24
source: 由 ZLake 案例讨论整理，结合公开资料
---

# 湖仓（Lakehouse）：在对象存储上补一层表语义

## 一句话理解

湖仓 = **对象存储 + 表抽象 + 多引擎**。数据本体仍是廉价对象存储里的文件（图片、点云、Parquet），但在此之上加了一层元数据，说明"哪些文件构成哪张表的哪个版本"。于是 Spark、StarRocks、训练平台都能像查数据库一样查这片湖——既保留湖的低成本与容纳多模态的能力，又拿到仓库的事务与结构化查询能力。

## 三种形态的差别

| 维度 | 数据仓库 | 数据湖 | 湖仓一体 |
|---|---|---|---|
| 存什么 | 结构化、清洗后的数据 | 任意格式的原始文件 | 原始文件 + 表级元数据 |
| Schema 时机 | Schema-on-Write（先建模） | Schema-on-Read（读完再解释） | 两者兼备：写入即登记，读取可演进 |
| 事务保证 | 强（数据库级） | 无（谁写谁负责） | ACID + 快照 |
| 多模态 | 弱，要先把数据转换进来 | 强，什么都放得下 | 强，但统一按表管理 |
| 多引擎 | 通常绑定单一引擎 | 各引擎各自扫文件 | 同一份表定义给所有引擎 |
| 主要代价 | 建模慢、原始数据进不来 | 容易变成"数据沼泽" | 元数据服务、索引、小文件都要运维 |

## 为什么会出现：两边的失败模式

**数据湖的失败模式**：能存不能查。文件堆在对象存储里，没有 schema、没有事务、没有版本；同一个"用户表"在不同团队手里有五种目录结构，最后没人说得清哪份数据可信。这就是"数据沼泽"。

**数据仓库的失败模式**：能查不能存。schema-on-write 意味着原始视频、点云、日志进不来，只能先把它们加工成规整的表；每新增一种数据形态，就要新建一条 ETL 链路与一套建模。

湖仓的出发点是把两者的边界往后推一格：**存储层保持"什么都能放"，元数据层提供"像表一样可靠"**。

```mermaid
flowchart TD
    A["查询 / 训练任务<br/>Spark · StarRocks · PAI"] --> B["表抽象层<br/>manifest · snapshot · schema"]
    B --> C["对象存储中的文件<br/>Parquet · 图片 · 点云 · 视频"]

    classDef step     fill:#eef2ff,stroke:#c7d2fe,color:#312e81,stroke-width:1.5px
    classDef action   fill:#fff7ed,stroke:#fdba74,color:#7c2d12,stroke-width:1.5px
    classDef decide   fill:#fef3c7,stroke:#fcd34d,color:#78350f,stroke-width:1.5px
    classDef branchNo fill:#f0fdf4,stroke:#86efac,color:#166534,stroke-width:1.5px
    classDef branchYes fill:#eef2ff,stroke:#c7d2fe,color:#3730a3,stroke-width:1.5px

    class A step
    class B action
    class C branchYes
```

`背景补充`：真正让湖仓成立的是三件事在差不多同一时期成熟——对象存储足够便宜且带宽够用、列存格式（Parquet/ORC）普及、开放表格式规范（Iceberg/Delta/Hudi）出现。缺任何一件，湖仓都只是概念。

## 四个关键机制

| 机制 | 解决什么 | 谁实现 |
|---|---|---|
| **快照与 manifest** | "这一版表由哪些文件构成"，读取时不会看到写了一半的中间状态 | 表格式（Iceberg/Delta/Hudi/Paimon） |
| **ACID 与并发控制** | 多作业同时写同一张表不出脏读；失败可回滚 | 表格式 + catalog 的提交协议 |
| **Schema 与分区演进** | 新增列、换分区策略不用重写历史数据 | 表格式 |
| **统一元数据服务** | 多引擎读同一份定义，而不是各自维护映射 | catalog（HMS/DLF 等） |

这四件事里，**湖仓自己只负责"组织与治理"，不负责"搬得快"**。吞吐、缓存、跨云分发属于存储工程（见 [面向 AI 训练与多云场景的存储工程地图](../distributed-systems/distributed-storage/ai-training-and-multicloud-storage-map.md)）。

## 四问判断法

判断一套系统是不是真的湖仓，问四个问题：

1. **换引擎还能读吗**：上层从 Spark 换成 StarRocks/Trino/训练框架，同一份数据能否直接查？
2. **能回到历史版本吗**：能不能查"上周那版数据集"？
3. **并发写有事务保证吗**：两个作业同时写，会不会读到半成品？
4. **加一种数据形态，是加列还是加链路**：接入新模态时，是扩 schema，还是要新建一套管理与查询链路？

四个都"是"，基本就是湖仓；只满足一两个，通常是"湖加了点仓的皮"。

## 常见误解

| 误解 | 实际 |
|---|---|
| 湖 + 仓 = 湖仓（两个系统并存） | 湖仓通常**只有一套存储**，表格式只是额外一份元数据 |
| 湖仓是某个具体产品 | 它是一组规范（表格式 + 事务协议）加若干服务的组合，常由多个产品拼成 |
| 湖仓必须上云 | MinIO 加 Iceberg 在本地机房也能搭，云只是省了运维 |
| 湖仓能取代数据仓库 | 分析型建模仍然需要，只是数据源从"独立仓"变成"湖上的表" |
| 湖仓适合实时链路 | 湖仓服务的是分钟/小时级迭代；毫秒级点查与在线推理仍走 OLTP / KV / 流式系统 |

## 代价与边界

- **元数据本身成为新系统**：catalog 高可用、快照清理、小文件合并（compaction）、索引一致性，都需要专人维护。湖仓省掉的是"搬运和拷贝"，不是"运维"。
- **表管理的是元数据，不是字节**：超大二进制（长视频、完整点云序列）一定以 URI 形式存在表里，收益取决于"索引值不值得维护"。
- **不适合高并发点查**：成千上万的随机小查询会打爆元数据服务，那是数据库的活。
- **删除是元数据操作**：逻辑删除只写墓碑，物理空间要靠 compaction 回收——这既是优势（回滚便宜）也是负担（要定期整理）。

## 我的理解

- **湖仓解决的是 join 问题，不是存储问题**。文件本来就能存，难的是用同一条查询把"视频片段、点云帧、向量相似度、车辆信息"圈进同一个结果集；表是让这些条件出现在同一条 SQL 里的最小公约数。
- **成本重心在元数据，不在数据**。一条数据从原始到可训练，被搬运的字节几乎不变，变的是索引、血缘、语义的丰富度；预算应该花在 catalog、索引、语义层上。
- **它和"清单驱动训练"是同一命题的两个层次**：清单（manifest）回答"训练消费哪批数据"，湖表回答"用什么原语把数据组织成可查询资产"（见 [自动驾驶训练数据管理最佳实践](../autonomous-driving/data-management.md)）。

## Related

- [Lance：面向 AI 的列式数据格式](./lance.md) — 湖仓里承载多模态与向量表的文件/数据集格式
- [用 200 行实现一个 Mini Lance](./mini-lance.md) — 把列存、随机读、版本、索引四个机制跑起来
- [卓驭 ZLake：万物皆表的多模态数据湖仓](../autonomous-driving/zlake-multimodal-lakehouse.md) — 湖仓在智驾场景的完整案例
- [自动驾驶训练数据管理最佳实践](../autonomous-driving/data-management.md) — 数据侧的方法论：分层、版本化、闭环
- [面向 AI 训练与多云场景的存储工程地图](../distributed-systems/distributed-storage/ai-training-and-multicloud-storage-map.md) — 底层存储与缓存

## References

- [Apache Iceberg 官方文档](https://iceberg.apache.org/docs/latest/)
- [Delta Lake 文档](https://docs.delta.io/)
- [Apache Hudi](https://hudi.apache.org/)
- [Apache Paimon](https://paimon.apache.org/)
- [Lance 官网](https://lancedb.github.io/lance/)
