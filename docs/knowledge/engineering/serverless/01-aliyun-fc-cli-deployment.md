---
title: 阿里云函数计算 CLI 部署（Serverless Devs）
type: guide
status: seed
tags: [Serverless, 阿里云, 函数计算, FC, Serverless-Devs, CLI, 部署, fc3]
created: 2026-12-18
updated: 2026-12-18
source: 阿里云函数计算文档 + Serverless Devs 官方文档
---

# 阿里云函数计算 CLI 部署（Serverless Devs）

## 一句话理解

> 阿里云 FC 的初始化、创建函数、配置触发器、部署上线**全部可以只用命令行完成**：Serverless Devs（命令 `s`）把控制台上的手动步骤收敛成一份 `s.yaml` + 一条 `s deploy`。

## 它解决什么问题

控制台部署的本质问题是**变更没有载体**：谁在什么时候改了超时时间、内存、环境变量，既不可 diff 也无法重放。Serverless Devs 把「函数 + 服务 + 触发器 + 规格」全部写成声明式 YAML，于是：

1. **可复现**——同一个 commit 能重建同一套线上资源；
2. **可 review**——配置改动进 MR，与代码一起评审；
3. **可 CI**——`s deploy -y` 一条命令嵌进流水线，不需要人工点确认；
4. **可多环境**——同一份配置用 `access` / `vars` 切换 dev、prod。

## 心智模型：三层抽象

```text
 本地目录                        云端资源
┌──────────────────┐           ┌───────────────────────────┐
│  s.yaml          │           │ service / 应用            │
│  ├─ access  ─────┼── 凭据 ──▶│  ├─ function（代码+入口）  │
│  ├─ resources    │           │  │   └─ trigger（HTTP/定时）│
│  │   └─ component│           │  └─ role / logstore ...    │
│  └─ vars         │           └───────────────────────────┘
│  code/  ─────────┼── 打包上传 ──▶ codeUri 指向的代码包
└──────────────────┘
        │
        └── s deploy ── 装依赖 → 打包 → 上传 → 创建/更新资源 → 回显访问地址
```

- **access**：一组云账号凭据（AccessKey / STS），存在本机 `~/.s/`，YAML 里只写它的别名；
- **应用（`s.yaml`）**：一份资源的集合描述，是「命令行版控制台」；
- **component**：真正干活的能力单元，FC 2.0 用 `fc`，FC 3.0 用 `fc3`——**它决定了 YAML 的写法**。

## 完整流程

### 1. 安装与凭据（一次性）

```bash
# 全局安装 Serverless Devs
npm install -g @serverless-devs/s

# 交互式添加凭据：按提示选 Alibaba Cloud，填 AccessKey ID / Secret，起个别名（如 default）
s config add
```

生产环境不要用主账号 AK：建议建 RAM 子账号，只授予函数计算相关权限，并在 CI 里用环境变量注入而不是落盘。

### 2. 初始化项目

```bash
# 从官方模板生成一个带 s.yaml 和示例代码的项目
s init devsapp/start-fc-http-nodejs18
```

模板会直接给出可跑的目录结构（`s.yaml` + `code/` + 示例入口），比自己从空白写起快得多。

### 3. 编辑 s.yaml

FC 3.0（当前主推）的写法是 `edition: 3.0.0` + `component: fc3` + `resources`：

```yaml
edition: 3.0.0
name: my-app
access: default

vars:                      # 全局变量，下面用 ${vars.region} 引用
  region: cn-hangzhou

resources:
  api:                     # 逻辑资源名，仅本地引用用
    component: fc3
    props:
      region: ${vars.region}
      functionName: api
      runtime: nodejs20
      code: ./code          # 代码目录（FC3 用 code，FC2 用 codeUri）
      handler: index.handler # 入口：文件名.导出方法名
      memorySize: 512
      timeout: 60
      triggers:
        - triggerName: http-trigger
          triggerType: http
          qualifier: LATEST
          triggerConfig:
            authType: anonymous
            methods: [GET, POST]
```

### 4. 一键部署

```bash
s deploy          # 交互式确认
s deploy -y       # 跳过确认，适合 CI
```

工具会依次：安装依赖（`package.json` / `requirements.txt`）→ 打包 → 上传 → 创建或更新函数与触发器，最后在终端打印 HTTP 触发器的公网地址。

## 生命周期命令

命令行覆盖的不只是部署，而是一整个开发闭环：

| 操作 | 命令 | 说明 |
|---|---|---|
| 本地构建 | `s build` | 本地编译、装依赖，产物进 `codeUri`/`code` 目录 |
| 本地运行（HTTP） | `s local start` | 拉起本地 HTTP server，模拟线上触发器 |
| 本地调用（事件） | `s local invoke` | 用一条事件 JSON 直接打函数 |
| 部署 | `s deploy` / `s deploy -y` | 后者跳过确认，用于自动化 |
| 远程调用 | `s invoke -e '{"key":"value"}'` | 直接触发**线上**函数做冒烟 |
| 查看日志 | `s logs` | 拉取函数运行日志，排障用 |
| 查看资源信息 | `s info` | 打印已部署资源的属性与地址 |
| 删除资源 | `s remove` | 按 YAML 声明的资源删除，**不可逆** |

## 容易踩的坑

**1. FC2 与 FC3 的 YAML 不能混写。** 网上大量老教程是 FC 2.0 的写法：

```yaml
# 旧：FC 2.0（edition 1.0.0 + component: fc + services）
edition: 1.0.0
services:
  my-service:
    component: fc
    props:
      service:
        name: my-service
      function:
        name: api
        codeUri: ./code
```

新模板是 `edition: 3.0.0` + `component: fc3` + `resources` + `vars`。混用会直接报 schema 校验错误——**先确认手上模板属于哪一代，再抄示例**。

**2. 模板名与 `runtime` 要对齐。** 从 `start-fc-http-nodejs18` 初始化却把 runtime 改成 `nodejs20`，可能撞上地域/组件支持差异；要么用对应版本的模板，要么先在控制台确认该 runtime 可用。

**3. 代码包里不该有的东西别打进去。** `.s/`、`node_modules` 缓存、`.git`、大 PDF 都会拖慢上传并挤压代码包体积上限，用忽略文件（`.signore` / 组件默认忽略规则）排除。

**4. 首次部署需要 RAM 角色权限。** 创建 service、绑日志库、生成执行角色都可能被拒，报错通常是权限问题而非配置问题——先看 RAM 子账号的授权范围。

**5. `s remove` 是真的删。** 它按 YAML 里的资源粒度删除（可细化到 `service` / `function` / `trigger` 层级），没有回收站。

## 我的理解

- Serverless Devs 的价值不在「省了几次点击」，而在于**把云资源纳入了代码仓库的变更流程**：配置跟代码同源、同一个 MR 评审、同一条流水线发布。这和 Kubernetes 用 YAML 描述工作负载是同一种思路——平台差异被收敛成声明式配置，工具负责收敛（reconcile）。
- 它的代价也很直接：**本地与线上的一致性边界变模糊了**。`s local start` 能模拟 HTTP 触发，但模拟不了真实的冷启动、IAM 权限、并发限流和触发器语义，所以「本地跑通了」不等于「线上没问题」，`s invoke` 冒烟这一步不能省。
- 选 FC2 还是 FC3 不是风格问题：`component` 决定了 SDK 版本、触发器字段名和后续所有示例能不能照抄，落项目时应该先在文档里把版本钉死。

## 待确认

- `s logs`（以及 cf. 控制台日志查询）在不同组件版本下的子命令差异，需要在 FC3 项目上实测一次。
- 定时触发器的 `triggerConfig` 在 FC3 中的 cron 表达式字段名与 FC2 是否一致。
- 灰度发布 / 版本（`qualifier`）在纯 CLI 流程里怎么配置权重。

## 相关

- [Serverless 专题总览](./index.md)
- [Kubernetes 入门](../kubernetes/) — 另一种「声明式配置 + 控制器收敛」的平台范式
