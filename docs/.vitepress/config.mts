import { defineConfig } from 'vitepress'
import { withMermaid } from 'vitepress-plugin-mermaid'
import texmath from 'markdown-it-texmath'
import katex from 'katex'

const isGitHubActions = process.env.GITHUB_ACTIONS === 'true'

export default withMermaid(
  defineConfig({
    title: 'My Second Brain',
    description: 'A personal knowledge system',
    lang: 'zh-CN',
  base: isGitHubActions ? '/second-brain/' : '/',
  lastUpdated: true,
  head: [],
    // AGENTS.md / README.md / templates/*.md 位于仓库根目录（docs/ 之外），
    // 但确实是真实存在的 Markdown，VitePress 无法把它们当站内页面解析，
    // 这里跳过死链检查。
    ignoreDeadLinks: true,
    themeConfig: {
    siteTitle: '🧠 My Second Brain',
    nav: [
      { text: 'Home', link: '/' },
      { text: 'Knowledge', link: '/knowledge/' },
      { text: 'Projects', link: '/projects/' },
      { text: 'Ideas', link: '/ideas/' },
      { text: 'Reading', link: '/reading/' },
      { text: 'Inbox', link: '/inbox/' },
      { text: 'Archives', link: '/archives/' }
    ],
    sidebar: {
      '/knowledge/': [
        { text: 'Knowledge', items: [
          { text: 'Overview', link: '/knowledge/' }
        ]},
        { text: 'AI', items: [
          { text: 'Overview', link: '/knowledge/ai/' },
          { text: 'Foundations', link: '/knowledge/ai/foundations/' },
          { text: 'Reinforcement Learning', link: '/knowledge/ai/foundations/reinforcement-learning/' },
          { text: '状态价值与 Bellman 方程', link: '/knowledge/ai/foundations/reinforcement-learning/state-values-and-bellman-equation' },
          { text: 'PPO', link: '/knowledge/ai/foundations/reinforcement-learning/ppo' },
          { text: 'GRPO', link: '/knowledge/ai/foundations/reinforcement-learning/grpo' },
          { text: 'Diffusion Models', link: '/knowledge/ai/foundations/diffusion/' },
          { text: 'DDIM 论文', link: '/knowledge/ai/foundations/diffusion/ddim-paper' },
          { text: 'Reasoning & Inference', link: '/knowledge/ai/foundations/reasoning/' },
          { text: '思维链论文详解', link: '/knowledge/ai/foundations/reasoning/chain-of-thought-papers' },
          { text: 'Training Optimization', link: '/knowledge/ai/foundations/training-optimization/' },
          { text: '最速下降的范数对偶框架', link: '/knowledge/ai/foundations/training-optimization/steepest-descent-duality-map' },
          { text: '谱范数与 RMS 几何', link: '/knowledge/ai/foundations/training-optimization/spectral-norm-rms-geometry' },
          { text: 'Muon 优化器', link: '/knowledge/ai/foundations/training-optimization/muon-optimizer' },
          { text: 'Bi-Maxwell 与 Muon 动量', link: '/knowledge/ai/foundations/training-optimization/bimaxwell-muon-physical-response' },
          { text: '平滑 Matrix-Polar 谱梯度流', link: '/knowledge/ai/foundations/training-optimization/smoothed-matrix-polar-spectral-gradient-flows' },
          { text: 'AI Systems', link: '/knowledge/ai/systems/' },
          { text: 'GPU 算子优化方法论', link: '/knowledge/ai/systems/gpu-kernel-optimization-methodology' },
          { text: 'GPU 全局内存访存模型', link: '/knowledge/ai/systems/gpu-memory-access-model' },
          { text: 'AI 开源源码精读', link: '/knowledge/ai/systems/ai-open-source-source-reading' },
          { text: 'CUTLASS / CuTe', link: '/knowledge/ai/systems/cutlass/' },
          { text: '并行策略（5D Parallelism）', link: '/knowledge/ai/systems/parallelism/' },
          { text: 'Semantica 知识图谱', link: '/knowledge/ai/systems/semantica' },
          { text: 'Attention 头变体：MHA/MQA/GQA/MLA', link: '/knowledge/ai/attention-head-variants' },
          { text: '网络结构（Transformer / ViT / DiT）', link: '/knowledge/ai/architectures/' },
          { text: 'Loss 与训练目标', link: '/knowledge/ai/losses/' }
        ]},
        { text: '网络结构', collapsed: true, items: [
          { text: '专题总览', link: '/knowledge/ai/architectures/' },
          { text: '01 Transformer 基本结构', link: '/knowledge/ai/architectures/01-transformer' },
          { text: '02 ViT：图像切 patch 当 token', link: '/knowledge/ai/architectures/02-vit' },
          { text: '03 DiT：扩散主干换成 Transformer', link: '/knowledge/ai/architectures/03-dit' },
          { text: '04 CNN 与 ResNet', link: '/knowledge/ai/architectures/04-cnn-and-resnet' },
          { text: '05 U-Net：编码-解码与跳跃连接', link: '/knowledge/ai/architectures/05-unet' },
          { text: '06 Swin：局部窗口与层次化', link: '/knowledge/ai/architectures/06-swin' },
          { text: '07 Mamba 与状态空间模型', link: '/knowledge/ai/architectures/07-mamba-and-ssm' },
          { text: '08 RoPE：旋转位置编码', link: '/knowledge/ai/architectures/08-rope' }
        ]},
        { text: 'Loss 与训练目标', collapsed: true, items: [
          { text: '专题总览', link: '/knowledge/ai/losses/' },
          { text: '01 回归损失：MSE / L1 / Huber', link: '/knowledge/ai/losses/01-regression-losses' },
          { text: '02 分类损失：CE / BCE / Focal', link: '/knowledge/ai/losses/02-classification-losses' },
          { text: '03 检测与分割损失：IoU 族 / DFL / Dice', link: '/knowledge/ai/losses/03-detection-and-segmentation-losses' },
          { text: '04 生成与表示学习损失', link: '/knowledge/ai/losses/04-generative-and-contrastive-losses' },
          { text: '05 多任务加权与数值稳定性', link: '/knowledge/ai/losses/05-loss-weighting-and-numerics' }
        ]},
        { text: '并行策略', collapsed: true, items: [
          { text: '专题总览', link: '/knowledge/ai/systems/parallelism/' },
          { text: '5D 并行组合逻辑', link: '/knowledge/ai/systems/parallelism/parallelism-overview' },
          { text: '张量并行：Megatron 式 TP', link: '/knowledge/ai/systems/parallelism/tensor-parallel-megatron' },
          { text: '序列并行 SP 与上下文并行 CP', link: '/knowledge/ai/systems/parallelism/sequence-context-parallelism' },
          { text: '流水线并行', link: '/knowledge/ai/systems/parallelism/pipeline-parallelism' },
          { text: '专家并行与 MoE', link: '/knowledge/ai/systems/parallelism/expert-parallel-moe' }
        ]},
        { text: 'CUTLASS / CuTe', collapsed: true, items: [
          { text: '专题总览', link: '/knowledge/ai/systems/cutlass/' },
          { text: '01 Tensor 与 Layout', link: '/knowledge/ai/systems/cutlass/01-cute-tensor-and-layout' },
          { text: '02 Copy 与线程分区', link: '/knowledge/ai/systems/cutlass/02-cute-copy-and-thread-partition' },
          { text: '03 TiledMMA 与 fragment', link: '/knowledge/ai/systems/cutlass/03-cute-tiled-mma' },
          { text: '04 GEMM 数据流', link: '/knowledge/ai/systems/cutlass/04-cute-gemm-pipeline' },
          { text: '05 Copy 规模核算与向量化', link: '/knowledge/ai/systems/cutlass/05-cute-copy-scaling-and-vectorization' },
          { text: '06 GEMM 三级 Tiling', link: '/knowledge/ai/systems/cutlass/06-gemm-three-level-tiling' },
          { text: '07 Permutation Layout', link: '/knowledge/ai/systems/cutlass/07-cute-permutation-layout' },
          { text: '08 MMA 指令语义与累加方向', link: '/knowledge/ai/systems/cutlass/08-mma-instruction-and-accumulation' },
          { text: '09 TiledCopy 核心原理', link: '/knowledge/ai/systems/cutlass/09-cute-tiled-copy-principle' },
          { text: '10 混合精度 MMA 与 FP8', link: '/knowledge/ai/systems/cutlass/10-cute-mixed-precision-mma' },
          { text: 'MMA Atom 官方文档译文', link: '/knowledge/ai/systems/cutlass/mma-atom-official-doc-zh' }
        ]},
        { text: 'FlashAttention', collapsed: true, items: [
          { text: '专题总览', link: '/knowledge/ai/systems/flash-attention/' },
          { text: '阅读导览', link: '/knowledge/ai/systems/flash-attention/flash-attention-reading-guide' },
          { text: '论文精读', link: '/knowledge/ai/systems/flash-attention/flashattention-paper-series' },
          { text: 'CUTE 入门', link: '/knowledge/ai/systems/flash-attention/cute-basics' },
          { text: 'CUTE TiledMMA（已归档至 CUTLASS）', link: '/knowledge/ai/systems/cutlass/03-cute-tiled-mma' },
          { text: '术语表与状态', link: '/knowledge/ai/systems/flash-attention/flash-attention-glossary-and-state-table' },
          { text: '系统地图', link: '/knowledge/ai/systems/flash-attention/flash-attention-system-map' },
          { text: '源码精读', link: '/knowledge/ai/systems/flash-attention/flash-attention-source-reading' },
          { text: '接口与 Autograd', link: '/knowledge/ai/systems/flash-attention/flash-attention-interface-and-autograd' },
          { text: 'Kernel 与 Launch', link: '/knowledge/ai/systems/flash-attention/flash-attention-kernel-and-launch' },
          { text: 'Kernel 细节', link: '/knowledge/ai/systems/flash-attention/flash-attention-kernel-details' },
          { text: 'PyTorch ATen 接入', link: '/knowledge/ai/systems/flash-attention/flash-attention-pytorch-aten-integration' }
        ]},
        { text: 'nanobot', collapsed: true, items: [
          { text: '专题总览', link: '/knowledge/ai/systems/nanobot/' },
          { text: '阅读指南', link: '/knowledge/ai/systems/nanobot/nanobot-source-reading-guide' },
          { text: '架构总览', link: '/knowledge/ai/systems/nanobot/nanobot-architecture-overview' },
          { text: 'AgentLoop / Runner', link: '/knowledge/ai/systems/nanobot/nanobot-agentloop-runner' },
          { text: 'ContextBuilder', link: '/knowledge/ai/systems/nanobot/nanobot-contextbuilder' },
          { text: 'Tool Registry', link: '/knowledge/ai/systems/nanobot/nanobot-tool-registry' },
          { text: 'Providers Registry', link: '/knowledge/ai/systems/nanobot/nanobot-providers-registry' },
          { text: 'Channel Manager', link: '/knowledge/ai/systems/nanobot/nanobot-channel-manager' }
        ]},
        { text: 'PyTorch', collapsed: true, items: [
          { text: '专题总览', link: '/knowledge/ai/systems/pytorch/' },
          { text: '项目概述', link: '/knowledge/ai/systems/pytorch/pytorch-overview' },
          { text: '整体架构', link: '/knowledge/ai/systems/pytorch/pytorch-architecture' },
          { text: 'C++ 核心模块', link: '/knowledge/ai/systems/pytorch/pytorch-cpp-core' },
          { text: 'Python 包结构', link: '/knowledge/ai/systems/pytorch/pytorch-python-package' },
          { text: '自动微分 autograd', link: '/knowledge/ai/systems/pytorch/pytorch-autograd' },
          { text: '神经网络 nn', link: '/knowledge/ai/systems/pytorch/pytorch-nn' },
          { text: '优化器 optim', link: '/knowledge/ai/systems/pytorch/pytorch-optim' },
          { text: 'TorchScript jit', link: '/knowledge/ai/systems/pytorch/pytorch-jit' },
          { text: 'FX 图变换', link: '/knowledge/ai/systems/pytorch/pytorch-fx' },
          { text: 'torch.compile 编译栈', link: '/knowledge/ai/systems/pytorch/pytorch-compile' },
          { text: '分布式训练', link: '/knowledge/ai/systems/pytorch/pytorch-distributed' },
          { text: '5D → 分布式源码精读路线', link: '/knowledge/ai/systems/pytorch/pytorch-distributed-source-reading' },
          { text: '集合通信原语', link: '/knowledge/ai/systems/pytorch/pytorch-collective-communication' },
          { text: 'FSDP 源码阅读指南', link: '/knowledge/ai/systems/pytorch/pytorch-fsdp' },
          { text: 'Reducer 类设计详解', link: '/knowledge/ai/systems/pytorch/pytorch-reducer' },
          { text: '程序导出 export', link: '/knowledge/ai/systems/pytorch/pytorch-export' },
          { text: '代码生成 torchgen', link: '/knowledge/ai/systems/pytorch/pytorch-torchgen' },
          { text: '依赖关系', link: '/knowledge/ai/systems/pytorch/pytorch-dependencies' },
          { text: '构建与运行', link: '/knowledge/ai/systems/pytorch/pytorch-build-run' },
          { text: '关键类参考', link: '/knowledge/ai/systems/pytorch/pytorch-key-classes' },
          { text: 'torch.compile Wiki 系列', collapsed: true, items: [
            { text: '01 架构总览', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/01-architecture-overview' },
            { text: '02 torch.compile 入口', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/02-torch-compile-entry' },
            { text: '03 TorchDynamo 前端', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/03-torchdynamo-frontend' },
            { text: '04 Guard 系统', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/04-guard-system' },
            { text: '05 缓存机制', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/05-cache-mechanism' },
            { text: '06 图断裂', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/06-graph-break' },
            { text: '07 AOTAutograd 中间层', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/07-aotautograd' },
            { text: '08 前向/反向分区策略', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/08-partition-strategy' },
            { text: '09 TorchInductor 后端', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/09-torchinductor-backend' },
            { text: '10 Lowering: FX → IR', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/10-lowering-fx-to-ir' },
            { text: '11 调度器与融合', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/11-scheduler-fusion' },
            { text: '12 代码生成', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/12-code-generation' },
            { text: '13 完整编译流程', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/13-full-compile-pipeline' },
            { text: '14 配置与模式', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/14-config-and-modes' },
            { text: '15 torch.fx 专题', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/15-torch-fx-special' },
            { text: '16 TorchDynamo 深入', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/16-torchdynamo-deep' },
            { text: '17 torch.compile 后端', link: '/knowledge/ai/systems/pytorch/torch-compile-wiki/17-compile-backend' }
          ]}
        ]},
        { text: 'Autonomous Driving', items: [
          { text: 'Overview', link: '/knowledge/autonomous-driving/' },
          { text: '训练数据管理', link: '/knowledge/autonomous-driving/data-management' },
          { text: 'ZLake 多模态湖仓（万物皆表）', link: '/knowledge/autonomous-driving/zlake-multimodal-lakehouse' },
          { text: 'Meta DB V2 设计解析', link: '/knowledge/autonomous-driving/meta-db-v2-design' },
          { text: 'BEV Data Manager 列式存储', link: '/knowledge/autonomous-driving/bev-data-manager' },
          { text: '端到端轨迹预测总览', link: '/knowledge/autonomous-driving/e2e-trajectory-diffusion-model' },
          { text: '六路 token 注意力编码', link: '/knowledge/autonomous-driving/six-modality-attention-encoder' },
          { text: '锚点扩散解码器', link: '/knowledge/autonomous-driving/anchor-diffusion-decoder' },
          { text: '轨迹预测 Loss 与评测指标', link: '/knowledge/autonomous-driving/trajectory-loss-and-metrics' },
          { text: '端到端训练闭环与数据管线', link: '/knowledge/autonomous-driving/e2e-training-pipeline' },
          { text: 'LiDAR 3D 检测（OpenPCDet 谱系）', collapsed: true, items: [
            { text: 'Overview', link: '/knowledge/autonomous-driving/lidar-detection/' },
            { text: '点、体素、柱：表征选择', link: '/knowledge/autonomous-driving/lidar-detection/representation' },
            { text: '从 anchor 到 center：检测头', link: '/knowledge/autonomous-driving/lidar-detection/detection-heads' },
            { text: '双阶段细化：RoI 特征', link: '/knowledge/autonomous-driving/lidar-detection/two-stage-refinement' },
            { text: '全稀疏检测：VoxelNeXt 与 DSVT', link: '/knowledge/autonomous-driving/lidar-detection/sparse-detection' },
            { text: '时序融合：MPPNet', link: '/knowledge/autonomous-driving/lidar-detection/temporal-fusion' },
            { text: '多模态融合：BEVFusion 与 TransFusion', link: '/knowledge/autonomous-driving/lidar-detection/multimodal-fusion' }
          ]}
        ]},
        { text: 'Distributed Systems', items: [
          { text: 'Overview', link: '/knowledge/distributed-systems/' },
          { text: '核心理论基础', link: '/knowledge/distributed-systems/distributed-systems-foundations' },
          { text: '分布式存储基础总览', link: '/knowledge/distributed-systems/distributed-storage/' },
          { text: 'AI 训练与多云存储地图', link: '/knowledge/distributed-systems/distributed-storage/ai-training-and-multicloud-storage-map' },
          { text: '分布式存储基础系列', collapsed: true, items: [
            { text: '块存储、文件存储与对象存储对比', link: '/knowledge/distributed-systems/distributed-storage/block-file-object-comparison' },
            { text: '分布式对象存储', link: '/knowledge/distributed-systems/distributed-storage/object-storage' },
            { text: '并行文件系统', link: '/knowledge/distributed-systems/distributed-storage/parallel-file-systems' },
            { text: 'NFS 部署与挂载', link: '/knowledge/distributed-systems/distributed-storage/nfs-deployment-and-mount' },
            { text: 'CephFS 部署、挂载与网络', link: '/knowledge/distributed-systems/distributed-storage/cephfs-deployment-and-mount' },
            { text: 'Mini CephFS：C++ 教学工程', link: '/knowledge/distributed-systems/distributed-storage/cephfs-cpp-demo' },
            { text: '副本、纠删码与放置', link: '/knowledge/distributed-systems/distributed-storage/replication-erasure-coding-placement' },
            { text: '一致性、共识与故障恢复', link: '/knowledge/distributed-systems/distributed-storage/consistency-consensus-failure' },
            { text: 'inode：文件身份与元数据', link: '/knowledge/distributed-systems/distributed-storage/inode-file-metadata' },
            { text: '元数据与性能瓶颈', link: '/knowledge/distributed-systems/distributed-storage/metadata-and-performance' },
            { text: 'Ceph、Lustre、MinIO 入门概览', link: '/knowledge/distributed-systems/distributed-storage/ceph-lustre-minio-overview' }
          ]},
          { text: '分布式网络', collapsed: true, items: [
            { text: '网络知识地图', link: '/knowledge/distributed-systems/networking/' },
            { text: '网卡与交换机', link: '/knowledge/distributed-systems/networking/nic-and-switch' }
          ]}
        ]},
        { text: 'Data Infrastructure', items: [
          { text: 'Overview', link: '/knowledge/data-infrastructure/' },
          { text: '湖仓（Lakehouse）', link: '/knowledge/data-infrastructure/lakehouse' },
          { text: 'Lance 列式格式', link: '/knowledge/data-infrastructure/lance' },
          { text: 'Mini Lance 实现', link: '/knowledge/data-infrastructure/mini-lance' }
        ]},
        { text: 'Engineering', items: [
          { text: 'Overview', link: '/knowledge/engineering/' },
          { text: 'RVV 算子开发', link: '/knowledge/engineering/rvv-operator-development' },
          { text: 'RVV 算子设计大赛', link: '/knowledge/engineering/rvv-operator-challenge' },
          { text: 'Fenwick Tree 加权采样', link: '/knowledge/engineering/fenwick-tree-weighted-sampling' },
          { text: 'uv Python 包管理', link: '/knowledge/engineering/uv-python-package-manager' },
          { text: 'pyproject.toml', link: '/knowledge/engineering/pyproject-toml' },
          { text: 'Profiling 专题', link: '/knowledge/engineering/profiling/' },
          { text: 'C++ 内存顺序专题', link: '/knowledge/engineering/cpp/' },
          { text: '面试 Coding 专题', link: '/knowledge/engineering/interview-coding/' },
          { text: 'MongoDB 与 PyMongo', link: '/knowledge/engineering/mongodb-pymongo-getting-started' },
          { text: 'ER 图', link: '/knowledge/engineering/er-diagram' },
          { text: 'UML 类图', link: '/knowledge/engineering/uml-class-diagram' },
          { text: 'DFD 数据流图', link: '/knowledge/engineering/dfd' },
          { text: 'Git on NFS', link: '/knowledge/engineering/git-on-nfs' },
          { text: 'Linux 挂载与磁盘查看', link: '/knowledge/engineering/linux-mount-and-disk-inspection' },
          { text: 'mmap 文件映射', link: '/knowledge/engineering/mmap-file-io' },
          { text: '训练数据缓存演示工程', link: '/knowledge/engineering/training-cache-demo' },
          { text: 'System Design 学习路线图', link: '/knowledge/engineering/system-design-learning-roadmap' },
          { text: '黑芝麻模型训练平台架构', link: '/knowledge/engineering/mlops-platform/black-sesame-training-platform' },
          { text: '局域网 Volcano 集群', link: '/knowledge/engineering/mlops-platform/lan-volcano-cluster' },
          { text: '千卡网络拓扑与 NCCL', link: '/knowledge/engineering/mlops-platform/thousand-gpu-network-topology' },
          { text: 'Serverless 专题', link: '/knowledge/engineering/serverless/' },
          { text: '阿里云 FC 的 CLI 部署', link: '/knowledge/engineering/serverless/01-aliyun-fc-cli-deployment' }
        ]},
        { text: '面试 Coding', collapsed: true, items: [
          { text: '专题总览与学习路线', link: '/knowledge/engineering/interview-coding/' },
          { text: '01 数组、哈希与前缀和', link: '/knowledge/engineering/interview-coding/01-array-hash-prefix-sum' },
          { text: '02 双指针与滑动窗口', link: '/knowledge/engineering/interview-coding/02-two-pointers-sliding-window' },
          { text: '03 链表、栈与队列', link: '/knowledge/engineering/interview-coding/03-linked-list-stack-queue' },
          { text: '04 二叉树、堆与二分搜索', link: '/knowledge/engineering/interview-coding/04-tree-heap-binary-search' },
          { text: '05 回溯、贪心与动态规划', link: '/knowledge/engineering/interview-coding/05-backtracking-greedy-dp' },
          { text: '06 图、拓扑排序与并查集', link: '/knowledge/engineering/interview-coding/06-graph-union-find' },
          { text: '07 区间、位运算与数学', link: '/knowledge/engineering/interview-coding/07-interval-bit-math' },
          { text: '08 C++ 实现与并发设计', link: '/knowledge/engineering/interview-coding/08-cpp-implementation-and-concurrency' },
          { text: '09 解题流程与复盘', link: '/knowledge/engineering/interview-coding/09-interview-method-and-checklist' },
          { text: '10 分主题练习清单', link: '/knowledge/engineering/interview-coding/10-practice-list' },
          { text: '题解：接雨水', link: '/knowledge/engineering/interview-coding/problems/trapping-rain-water' }
        ]},
        { text: 'Kubernetes', collapsed: true, items: [
          { text: '专题总览', link: '/knowledge/engineering/kubernetes/' },
          { text: '01 容器与网络前置', link: '/knowledge/engineering/kubernetes/01-prerequisites-containers-and-networking' },
          { text: '02 架构与控制循环', link: '/knowledge/engineering/kubernetes/02-architecture-and-control-loop' },
          { text: '03 kubectl、对象与 YAML', link: '/knowledge/engineering/kubernetes/03-kubectl-objects-and-yaml' },
          { text: '04 Pod 与多容器模式', link: '/knowledge/engineering/kubernetes/04-pods-and-container-patterns' },
          { text: '05 Workload 与任务', link: '/knowledge/engineering/kubernetes/05-workloads-deployments-and-jobs' },
          { text: '06 Service、Ingress 与 DNS', link: '/knowledge/engineering/kubernetes/06-services-networking-ingress-and-dns' },
          { text: '07 ConfigMap 与 Secret', link: '/knowledge/engineering/kubernetes/07-configuration-configmap-and-secrets' },
          { text: '08 PV、PVC 与 CSI', link: '/knowledge/engineering/kubernetes/08-storage-pv-pvc-and-csi' },
          { text: '09 资源、调度与扩缩容', link: '/knowledge/engineering/kubernetes/09-resources-scheduling-and-autoscaling' },
          { text: '10 RBAC 与 Pod 安全', link: '/knowledge/engineering/kubernetes/10-security-rbac-and-pod-security' },
          { text: '11 Helm 包管理', link: '/knowledge/engineering/kubernetes/11-helm-and-package-management' },
          { text: '12 可观测性与排障', link: '/knowledge/engineering/kubernetes/12-observability-and-troubleshooting' },
          { text: '13 CRD、Operator 与生产', link: '/knowledge/engineering/kubernetes/13-crd-operators-and-production-next-steps' }
        ]},
        { text: 'Profiling', collapsed: true, items: [
          { text: '专题总览', link: '/knowledge/engineering/profiling/' },
          { text: '01 系统层观测（htop / nvidia-smi）', link: '/knowledge/engineering/profiling/01-system-level-observability' },
          { text: '02 Python profiling', link: '/knowledge/engineering/profiling/02-python-profiling' },
          { text: '03 PyTorch 显存 profiling', link: '/knowledge/engineering/profiling/03-pytorch-memory-profiling' },
          { text: '04 PyTorch latency profiling', link: '/knowledge/engineering/profiling/04-pytorch-latency-profiling' },
          { text: '05 Nsight Systems (nsys)', link: '/knowledge/engineering/profiling/05-nsight-systems-nsys' },
          { text: '06 Nsight Compute (ncu)', link: '/knowledge/engineering/profiling/06-nsight-compute-ncu' },
          { text: '07 PyTorch 分布式训练性能分析', link: '/knowledge/engineering/profiling/07-pytorch-distributed-profiling' },
          { text: '08 磁盘 IO 压测', link: '/knowledge/engineering/profiling/08-disk-io-benchmark' }
        ]},
        { text: 'C++', collapsed: true, items: [
          { text: '内存顺序专题总览', link: '/knowledge/engineering/cpp/' },
          { text: '面试高频问题 Q&A', link: '/knowledge/engineering/cpp/interview-qa' },
          { text: '01 顺序为什么会变', link: '/knowledge/engineering/cpp/01-reordering-and-cache-coherence' },
          { text: '02 六种内存顺序全景', link: '/knowledge/engineering/cpp/02-six-memory-orders' },
          { text: '03 各架构的内存模型与屏障指令', link: '/knowledge/engineering/cpp/03-barriers-by-architecture' },
          { text: '04 无锁实战：自旋锁 / SPSC / RCU', link: '/knowledge/engineering/cpp/04-lock-free-patterns' },
          { text: '05 检测、验证与查看真实指令', link: '/knowledge/engineering/cpp/05-detection-and-tools' },
          { text: '06 虚函数与虚函数表', link: '/knowledge/engineering/cpp/06-virtual-functions-and-vtable' },
          { text: '07 STL 容器常用方法速查', link: '/knowledge/engineering/cpp/07-stl-containers-api' }
        ]},
        { text: 'Learning', items: [
          { text: 'Overview', link: '/knowledge/learning/' },
          { text: '如何学习：方法地图', link: '/knowledge/learning/how-to-learn-systematically' },
          { text: '源码阅读方法', link: '/knowledge/learning/code-reading/' },
          { text: '审计 / 上手 / 深读', link: '/knowledge/learning/code-reading/codebase-review-modes' },
          { text: '新代码库阅读导览', link: '/knowledge/learning/code-reading/codebase-reading-guide' }
        ]},
        { text: 'Investing', items: [
          { text: 'Overview', link: '/knowledge/investing/' },
          { text: '价值投资学习路线图', link: '/knowledge/investing/value-investing-learning-roadmap' },
          { text: '价值投资入门', link: '/knowledge/investing/value-investing-intro' },
          { text: '上市公司财报阅读指南', link: '/knowledge/investing/financial-statement-reading' },
          { text: '判断贵不贵：估值地图', link: '/knowledge/investing/valuation/' },
          { text: '什么是"贵"', link: '/knowledge/investing/valuation/01-what-is-expensive' },
          { text: '绝对估值', link: '/knowledge/investing/valuation/02-absolute-valuation' },
          { text: '相对估值：倍数工具箱', link: '/knowledge/investing/valuation/03-relative-multiples' },
          { text: '按生意类型选尺子', link: '/knowledge/investing/valuation/04-multiples-by-business-type' },
          { text: '交叉验证与检查清单', link: '/knowledge/investing/valuation/05-cross-checks-and-checklist' }
        ]},
        { text: 'Mathematics', items: [
          { text: 'Overview', link: '/knowledge/mathematics/' },
          { text: '高斯分布', link: '/knowledge/mathematics/gaussian-distribution' },
          { text: 'Lagrangian 与约束优化', link: '/knowledge/mathematics/lagrangian-and-constrained-optimization' },
          { text: '奇异值分解 SVD', link: '/knowledge/mathematics/singular-value-decomposition' },
          { text: '群论与抽象代数专题', link: '/knowledge/mathematics/group-theory/' }
        ]},
        { text: '群论与抽象代数', collapsed: true, items: [
          { text: '专题总览', link: '/knowledge/mathematics/group-theory/' },
          { text: '01 群论导论', link: '/knowledge/mathematics/group-theory/01-introduction-to-group-theory' },
          { text: '02 模 n 加法群与二面体群', link: '/knowledge/mathematics/group-theory/02-mod-n-and-dihedral-groups' },
          { text: '03 对称群与循环群', link: '/knowledge/mathematics/group-theory/03-symmetric-and-cyclic-groups' },
          { text: '04 群的性质（上）', link: '/knowledge/mathematics/group-theory/04-group-properties-I' },
          { text: '05 群的性质（下）', link: '/knowledge/mathematics/group-theory/05-group-properties-II' },
          { text: '06 正规子群与商群', link: '/knowledge/mathematics/group-theory/06-normal-subgroup-and-quotient-group' },
          { text: '07 自同构、直积与半直积', link: '/knowledge/mathematics/group-theory/07-automorphism-and-products' },
          { text: '08 同构定理（上）', link: '/knowledge/mathematics/group-theory/08-isomorphism-theorems-I' },
          { text: '09 同构定理（下）与有限阿贝尔群分类', link: '/knowledge/mathematics/group-theory/09-isomorphism-theorems-II' },
          // 本站自写（非课程系列）
          { text: '群论基础', link: '/knowledge/mathematics/group-theory/group-theory-basics' },
          { text: '置换的符号与行列式', link: '/knowledge/mathematics/group-theory/permutation-sign-and-determinant' },
          { text: '魔方群的数学结构', link: '/knowledge/mathematics/group-theory/rubiks-cube-group-theory' },
          { text: '魔方层先法实操', link: '/knowledge/mathematics/group-theory/rubiks-cube-solving-guide' }
        ]}
      ],
      '/projects/': [{ text: 'Projects', items: [
        { text: 'Overview', link: '/projects/' },
        { text: 'Second Brain 工作流', link: '/projects/second-brain-workflow' },
        { text: '把某个主题打印成一份文档', link: '/projects/topic-print-workflow' },
        { text: '迭代路线图', link: '/projects/second-brain-iteration-roadmap' },
        { text: 'Team Brain 计划', link: '/projects/team-brain-plan' }
      ]}],
      '/ideas/': [{ text: 'Ideas', items: [{ text: 'Overview', link: '/ideas/' }] }],
      '/reading/': [{ text: 'Reading', items: [{ text: 'Overview', link: '/reading/' }] }],
      '/archives/': [{ text: 'Archives', items: [{ text: 'Overview', link: '/archives/' }] }],
      '/inbox/': [{ text: 'Inbox', items: [
        { text: 'Overview', link: '/inbox/' }
      ]}]
    },
    search: { provider: 'local' },
    socialLinks: [{ icon: 'github', link: 'https://github.com/stevexiaofei/second-brain' }],
    editLink: {
      pattern: 'https://github.com/stevexiaofei/second-brain/edit/main/docs/:path',
      text: 'Edit this page on GitHub'
    },
    outline: { level: [2, 3] },
    footer: { message: 'Knowledge belongs to me.', copyright: 'My Second Brain' }
  },
  markdown: {
    config: (md) => {
      // markdown-it-texmath 默认输出 <eq>/<eqn> 自定义标签，VitePress 会把它们当作未注册的
      // Vue 组件，构建产物里公式内容会被剥成空占位（<section><!----></section>）。
      // 这里在挂载 texmath 后改写其规则模板，换成 Vue 中性的 span 标签；
      // 公式本体仍由 KaTeX 渲染，class 保持 katex 默认输出，样式不受影响。
      const vueSafe = (tmpl) => tmpl
        .replace('<eqn>', '<span class="texmath-eqn">')
        .replace('</eqn>', '</span>')
        .replace('<eq>', '<span class="texmath-eq">')
        .replace('</eq>', '</span>')
      for (const group of Object.values(texmath.rules)) {
        for (const rule of [...(group.inline || []), ...(group.block || [])]) {
          if (typeof rule.tmpl === 'string' && (rule.tmpl.includes('<eqn>') || rule.tmpl.includes('<eq>'))) {
            rule.tmpl = vueSafe(rule.tmpl)
          }
        }
      }
      md.use(texmath, { engine: katex, delimiters: 'dollars', katexOptions: { throwOnError: false } })
    }
  },
  // vitepress-plugin-mermaid 通过 withMermaid(config) 增强 UserConfig，
  // mermaid 配置必须作为 defineConfig 的顶层字段，而不是第二个参数。
  mermaid: {
    theme: 'neutral',
    themeVariables: {
      fontSize: '20px',
      fontFamily: '"Inter","PingFang SC","Microsoft YaHei",system-ui,sans-serif',
      noteFontSize: '16px',
      labelFontSize: '18px',
      edgeLabelBackground: '#f1f5f9',
      tertiaryColor: '#f1f5f9'
    },
    // Mermaid.vue already renders each graph explicitly. Auto-scanning .mermaid again can
    // parse the injected SVG as a graph and replace it with an error box on first load.
    startOnLoad: false,
    securityLevel: 'loose',
    flowchart: { useMaxWidth: false, htmlLabels: true, curve: 'basis' },
    sequence: { useMaxWidth: false, wrap: true, actorMargin: 50 },
    class: { useMaxWidth: false },
    state: { useMaxWidth: false },
    er: { useMaxWidth: false },
    gantt: { useMaxWidth: false }
  }
  })
)
