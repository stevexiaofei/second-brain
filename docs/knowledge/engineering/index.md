# 🛠 Engineering

## 笔记索引

- [黑芝麻模型训练平台架构解析](./mlops-platform/black-sesame-training-platform.md) — 混合云 AI 训练平台：ACK 统一调度、双入口管理、存储分层与可观测性
- [RVV 算子开发必备基础知识](./rvv-operator-development.md) — RISC-V Vector Extension 的核心概念、编程模型、intrinsics 命名和算子开发流程
- [RVV 算子设计大赛备考指南](./rvv-operator-challenge.md) — 基于大赛三张设计图（Local Buffer/Mode/Intrinsics/DAG）的 Softmax 实战
- [分布式存储专题](../distributed-systems/distributed-storage/) — 存储语义、一致性、对象/文件/块存储及面向 AI 训练与多云的工程场景地图
- [Fenwick Tree 与动态加权采样](./fenwick-tree-weighted-sampling.md) — 树状数组原理与 O(logN) 加权采样
- [uv — 极速 Python 包管理工具](./uv-python-package-manager.md) — Astral 出品的一体化 Python 工具链
- [pyproject.toml — Python 项目的声明式控制面](./pyproject-toml.md) — 项目元数据、构建后端与开发工具配置的标准入口
- [Profiling 专题](./profiling/) — 性能问题的分层排查工具箱：htop → py-spy → torch.profiler → nsys → ncu
- [C++ 内存顺序专题](./cpp/) — 从编译器重排/CPU 乱序/缓存一致性，到六种内存顺序、各架构屏障与无锁实战
- [面试 Coding 专题](./interview-coding/) — 按数组、双指针、树、图、DP、C++ 实现和面试流程组织的高频解题模式
- [C++ 面试高频问题 Q&A](./cpp/interview-qa.md) — 43 道高频题按主题分组的短答案，与内存顺序专题交叉引用
- [Kubernetes 入门 Wiki](./kubernetes/) — 按 roadmap.sh 路径学习容器编排、工作负载、网络、存储、安全与运维
- [MongoDB 与 PyMongo 入门指南](./mongodb-pymongo-getting-started.md) — Python 文档数据库入门：CRUD、索引、聚合与建模
- [ER 图（实体-关系图）](./er-diagram.md) — 数据库概念设计的图形化工具
- [UML 类图（Class Diagram）](./uml-class-diagram.md) — 面向对象设计的静态结构图
- [DFD（数据流图）](./dfd.md) — 描述数据流动与加工的结构化分析工具
- [Git on NFS](./git-on-nfs.md) — 工程踩坑经验
- [Linux 挂载与磁盘查看指南](./linux-mount-and-disk-inspection.md) — mount/findmnt/mountpoint/df/lsblk 的分工，NFS 挂载与 /etc/fstab 排查
- [mmap：把文件当内存访问的优化与代价](./mmap-file-io.md) — 虚拟地址映射文件、缺页路径、零拷贝边界与 msync 持久化
- [训练数据缓存演示工程](./training-cache-demo.md) — 可运行的 C++ shard 缓存：LRU、预取、checksum 与 buffered/mmap/O_DIRECT 后端
- [System Design 学习路线图](./system-design-learning-roadmap.md) — 从需求建模、容量估算、存储与分布式系统，到可靠性、平台工程和 AI 基础设施的系统设计路线
- [MLOps 平台专题](./mlops-platform/) — 混合云训练平台架构：双入口管理、ACK 统一调度、开发与训练分离、存储分层
- [MLOps 平台专题](./mlops-platform/) — 混合云模型训练平台架构：ACK 统一调度、双入口管理、存储分层与可观测性
- [Serverless 专题](./serverless/) — 用声明式 YAML + CLI 替代控制台点选，让函数部署可复现、可 review
- [阿里云 FC 的 CLI 部署（Serverless Devs）](./serverless/01-aliyun-fc-cli-deployment.md) — `s init` → `s.yaml` → `s deploy` 一条命令上线，附生命周期命令与 FC2/FC3 差异

## Linux

- Process
- Filesystem
- Networking
- Performance

## Docker

- Images
- Containers
- Volumes
- Networking
- GPU
- Buildx

## Git

- Branching
- Merge
- Rebase
- Performance
- Git on NFS

## Infrastructure

- NFS
- Storage
- Proxy
- CI/CD
