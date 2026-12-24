---
title: Serverless 专题
type: index
status: seed
tags: [Serverless, FaaS, 函数计算, 部署, 云原生]
created: 2026-12-18
updated: 2026-12-18
source: 个人整理 + 云厂商官方文档
---

# ☁️ Serverless 专题

## 这是什么

Serverless（无服务器）不是「没有服务器」，而是**服务器不再由使用者管理**：你只提交函数代码和一份描述配置，平台负责扩缩容、打补丁、按量计费。最典型的形态是 FaaS（Function as a Service）——一个函数 = 一段代码 + 一个入口 + 一组触发器（HTTP / 定时 / 消息队列 / 对象存储事件）。

这个专题关注的是**工程侧**的问题：怎么把「点控制台」变成「写配置 + 跑命令」，让部署可复现、可 review、可进 CI。

## 为什么不只用控制台

| 控制台点选 | 配置化（IaC / CLI） |
|---|---|
| 环境即「某人点出来的」，不可复现 | 部署描述进 Git，随时重建 |
| 改配置无法 review、无法追溯 | `s.yaml` 可 diff、可 MR review |
| 多环境（dev/prod）靠手工记忆 | 一份配置 + 变量切换 |
| CI 里无法复用 | 一行命令即可嵌入流水线 |

对于认真跑的线上服务，控制台只应作为**观测与排障界面**，而不应作为**变更来源**。

## 平台速览

不同厂商的 FaaS 语义相近，差异主要在触发器生态、冷启动策略、单实例规格上限与部署工具链。

| 平台 | 部署 CLI / 工具 | 配置载体 |
|---|---|---|
| 阿里云函数计算（FC） | Serverless Devs（`s`） | `s.yaml` |
| AWS Lambda | AWS SAM / Serverless Framework / CDK | `template.yaml` / `serverless.yml` |
| 腾讯云云函数（SCF） | Serverless Framework（`serverless`）/ `sls` | `serverless.yml` |
| Cloudflare Workers | `wrangler` | `wrangler.toml` |

## 笔记索引

- [阿里云函数计算 CLI 部署（Serverless Devs）](./01-aliyun-fc-cli-deployment.md) — 用一条 `s deploy` 完成函数、触发器与配置的创建/更新，附完整生命周期命令与 FC2/FC3 差异

## 待补充

- 冷启动成因与缓解手段（预留实例、快照、依赖瘦身）
- 触发器模型（HTTP / 定时 / OSS 事件 / MNS）与幂等设计
- 本地调试与线上一致性：`s local start` 的能力边界
