# 🗄️ Data Infrastructure

> 数据基础设施：数据以什么形态存放、如何被组织成"可查询的资产"、以及多模态/向量数据在湖仓里的落地方式。

## 笔记索引

- [湖仓（Lakehouse）：在对象存储上补一层表语义](./lakehouse.md) — 数仓/数据湖/湖仓的差别、四个关键机制、四问判断法、常见误解与边界
- [Lance：面向 AI 的列式数据格式](./lance.md) — 为什么 Parquet 不够、三个设计取向、与 Iceberg 的层次关系、适用判断
- [用 200 行实现一个 Mini Lance](./mini-lance.md) — 列存 / 随机读 / 版本 / 索引的可运行实现，含实测字节数与实验清单

## 相关专题

- [自动驾驶训练数据管理](../autonomous-driving/data-management.md) — 数据侧方法论：存储分层、版本化、标注质量、闭环
- [卓驭 ZLake：万物皆表的多模态数据湖仓](../autonomous-driving/zlake-multimodal-lakehouse.md) — 云上湖仓的完整案例（DLF + Spark/Ray + StarRocks + PAI + Ontology）
- [面向 AI 训练与多云场景的存储工程地图](../distributed-systems/distributed-storage/ai-training-and-multicloud-storage-map.md) — 对象存储、PFS、缓存加速的底层原理

## 建议阅读顺序

1. 先看湖仓，建立"存储 / 表 / 引擎"三层的心智模型；
2. 再看 Lance，理解多模态与向量数据为什么需要另一种文件与索引布局；
3. 最后跑一遍 Mini Lance，把"列裁剪、随机读、版本、索引"从名词变成可度量的字节数。
