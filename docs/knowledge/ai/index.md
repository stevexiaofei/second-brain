# 🤖 Artificial Intelligence

AI 知识按两条主线组织：**基础与方法**回答模型为什么有效，**系统与实现**回答它们如何在真实软件和硬件上运行。

- [AI Foundations](./foundations/) — 算法、模型与训练方法总入口
- [Reinforcement Learning](./foundations/reinforcement-learning/) — 状态价值、Bellman 方程、PPO 与 GRPO
- [Diffusion Models](./foundations/diffusion/) — 扩散模型与生成过程；当前从 DDIM 论文切入
- [Reasoning & Inference](./foundations/reasoning/) — Chain-of-Thought 及其推理方法演进
- [Training Optimization](./foundations/training-optimization/) — 优化器、更新几何、数值稳定性与训练动力学
- [Attention 头变体：MHA / MQA / GQA / MLA](./attention-head-variants.md) — 同一公式在"KV 头共享"维度上的谱系，KV cache 内存权衡

## 网络结构
- [网络结构知识地图](./architectures/) — 现代架构总入口：Transformer / ViT / DiT 与家族谱系、选型判断
- [Transformer 基本结构](./architectures/01-transformer.md) — 自注意力、多头、FFN、残差与 LN、位置编码
- [ViT：把图像切成 patch 当 token](./architectures/02-vit.md) — 视觉 token 化与归纳偏置的取舍
- [DiT：把扩散模型的主干换成 Transformer](./architectures/03-dit.md) — latent patch + adaLN-Zero 条件注入
- [CNN 与 ResNet](./architectures/04-cnn-and-resnet.md) — 卷积三性质、残差块、BatchNorm、深度可分离卷积
- [U-Net](./architectures/05-unet.md) — 编码-解码 + 跳跃连接；扩散模型的经典主干
- [Swin Transformer](./architectures/06-swin.md) — 局部窗口注意力 + 移位窗口 + 层次化特征
- [Mamba 与状态空间模型](./architectures/07-mamba-and-ssm.md) — 线性复杂度序列建模与选择性 SSM
- [RoPE：旋转位置编码](./architectures/08-rope.md) — 用旋转把相对位置写进内积；实现、坑与长度外推

## Loss 与训练目标
- [Loss 知识地图](./losses/) — 按输出空间选 loss，横切问题（权重、数值稳定、类别不平衡）
- [回归损失：MSE / L1 / Huber / SmoothL1](./losses/01-regression-losses.md) — 平方放不放大的区别，对应不同噪声假设
- [分类损失：CE / BCE / Focal / Label Smoothing](./losses/02-classification-losses.md) — 梯度恰好是"预测减标签"
- [检测与分割损失：IoU 族 / DFL / Dice](./losses/03-detection-and-segmentation-losses.md) — 结构化目标需要结构化 loss
- [生成与表示学习损失：ELBO / 扩散 / InfoNCE / Triplet](./losses/04-generative-and-contrastive-losses.md) — 约束分布之间的关系
- [多任务加权与数值稳定性](./losses/05-loss-weighting-and-numerics.md) — 权重、reduction、AMP、梯度累积

## Systems
- [AI 开源项目源码精读指南](./systems/ai-open-source-source-reading.md) — Framework、Runtime、Compiler、Distributed 与 GPU 项目路线
- [PyTorch 专题](./systems/pytorch/) — 框架架构、autograd、编译栈、分布式训练与源码阅读
- [FlashAttention 专题](./systems/flash-attention/) — 论文原理、系统地图、源码、kernel 与 PyTorch 接入
- [CUTLASS / CuTe 专题](./systems/cutlass/) — Tensor、Layout、TiledCopy、TiledMMA 与 GEMM 数据流
- [nanobot 专题](./systems/nanobot/) — Agent Runtime 的架构与组件源码精读
- [Semantica](./systems/semantica.md) — Agent 的知识图谱、溯源和确定性推理基础设施

## 目前的知识缺口

以下是后续应逐步补成原子笔记的基础主题，暂不创建空链接：

- LLM：Attention 机制详解、Pre-training、Post-training、RLHF、DPO
- Reinforcement Learning：MDP、Policy Gradient、Actor-Critic、GAE、RLOO
- Diffusion：DDPM、Score Matching、ELBO / VLB、KL 散度、VAE
- Agents：Tool Use、Function Calling、MCP、Planning、Memory、Reflection
