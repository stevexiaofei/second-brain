---
title: Swin Transformer：局部窗口注意力与层次化特征
type: concept
status: seed
tags: [Swin, Window-Attention, Shifted-Window, Hierarchical, Relative-Position-Bias, Backbone]
created: 2026-12-15
updated: 2026-12-15
source: 'Liu et al., "Swin Transformer: Hierarchical Vision Transformer using Shifted Windows" (ICCV 2021)'
---

# Swin Transformer

> [网络结构](./index.md) 系列第 6 篇。前置：[ViT](./02-vit.md)。

## 一句话理解

**把注意力限制在局部窗口里（省算力），再让窗口错位移动（跨窗交流），同时像 CNN 那样逐级下采样得到多尺度特征。** 名字里 "Swin" = **S**hifted **win**dows。

## 它补的是 ViT 的两个短板

| ViT 的问题 | Swin 的做法 |
|---|---|
| 全局注意力 $O(N^2)$，高分辨率图像 token 一多就炸 | 只在 $M\times M$ 窗口内做注意力 → 复杂度对图像尺寸**线性** |
| 只有单一分辨率（一个 16×16 网格） | Patch Merging 逐级下采样 → **4 个 scale** 的特征图 |

后者尤其关键：检测/分割需要多尺度特征，原生 ViT 给不出来（所以很多 early ViT 检测模型要额外接 FPN 式结构）。

## 一、整体结构

```text
输入 H×W×3
  │  Patch Partition（4×4 切块）+ Linear Embedding
  ▼
Stage 1:  H/4 × W/4 × C      ← [W-MSA / SW-MSA] × 2
  │  Patch Merging（2×2 邻域合并，通道 ×2）
  ▼
Stage 2:  H/8 × W/8 × 2C
  ▼  ...
Stage 3:  H/16 × W/16 × 4C
  ▼  ...
Stage 4:  H/32 × W/32 × 8C
```

每个 stage 内部都是 **W-MSA 与 SW-MSA 成对交替**出现（成对是必须的，原因见 §2.2）。

## 二、两个核心机制

### 2.1 窗口注意力：把复杂度从平方变线性

设特征图 $h\times w$、通道 $C$，窗口大小 $M=7$：

$$
\Omega(\mathrm{MSA})=4hwC^2+2(hw)^2C
\qquad\text{vs}\qquad
\Omega(\mathrm{W\text{-}MSA})=4hwC^2+2M^2hwC
$$

第二项从 $(hw)^2$ 变成 $M^2 hw$ —— **对图像尺寸线性**，与全局注意力在 $n$ 变大时的差距就是量级上的。

代价是：窗口之间不通信了。如果只做窗口注意力，模型能力会退化成"一堆局部块"。

### 2.2 Shifted Window：让窗口错位来跨窗交流

做法：相邻两层里，一层按常规窗口划分（W-MSA），下一层把窗口整体**平移半个窗口**（$(M/2, M/2)$），再划一次（SW-MSA）。

- 平移后新的窗口就横跨了原来的窗口边界 → 跨窗信息得以交换
- 实现上为了不真的增加窗口数量，用 **cyclic shift（循环位移）** 把特征搬到角落，再 reset 回来；同时加一个 **attention mask**，防止"绕回来"的像素错误地互相注意
- **必须交替**：只有 W-MSA 会失去跨窗交互；只有 SW-MSA 则不连续

这一步是 Swin 最"工程味"的地方：思想简单，但实现里移位 + mask 很容易写错。

### 2.3 相对位置偏置

注意力里加一个可学习的相对位置偏置 $B\in\mathbb{R}^{(2M-1)\times(2M-1)}$：

$$
\mathrm{Attention}(Q,K,V)=\mathrm{softmax}\!\left(\frac{QK^\top}{\sqrt{d}}+B\right)V
$$

比绝对位置编码更适合窗口内相对关系，参数也少（只看相对偏移）。

## 三、Patch Merging：怎么造多尺度

把 $2\times2$ 相邻的 4 个 token 在通道维拼起来（通道变 4C），再线性层降到 2C。

- 分辨率减半、通道翻倍 —— 与 CNN 里 stride-2 卷积的"下采样 + 扩通道"完全同构
- 这正是它和 [U-Net](./05-unet.md) / ResNet 那种**层次化特征**能对齐的原因

## 四、结果与变体

- Swin-T / S / B / L 四档；在 COCO 检测、ADE20K 分割上刷新了当时的 SOTA，证明"Transformer 也能当通用视觉 backbone"
- Swin V2：把训练放大到 3B 参数、改进窗口分辨率的问题，顺便给出了扩展性分析
- 后续大量工作（如检测、BEV 感知、视频）都沿用"层次化 + 局部窗口"的思路

## 五、常见误解

1. **"Swin 就是小窗口版的 ViT"**：如果只有 W-MSA，它确实退化成局部；**SW-MSA 与 patch merging 才是关键**。
2. **"窗口注意力削弱了全局建模"**：深度足够时，跨窗交互经多层累积可以覆盖全图，只是路径变长了（类似 CNN 的深层感受野）。
3. **"移位窗口只是省算力的技巧"**：它解决的是"局部窗口导致的信息隔离"，是能力问题不是效率问题。

## 我的理解

- Swin 的本质是**"用局部性换复杂度"**：它把 CNN 的核心优势（局部 + 层次化 + 线性复杂度）还给了 Transformer，同时保留了内容寻址的注意力。
- 它揭示了架构设计的一个通用手法：**把 $O(n^2)$ 的全连接图论结构改成 $O(n)$ 的局部图，再用"轮换/移位"补回连通性**——后来很多高效注意力都在重复这个思路。

## Related

- [ViT](./02-vit.md) — 它要修的原型
- [CNN 与 ResNet](./04-cnn-and-resnet.md) — 层次化与感受野的对照
- [U-Net](./05-unet.md) — 另一种"多尺度 + 跳跃连接"的组织方式
- [Transformer 基本结构](./01-transformer.md) — 注意力公式与复杂度
- [网络结构知识地图](./index.md)

## References

- Liu et al., *Swin Transformer: Hierarchical Vision Transformer using Shifted Windows* (ICCV 2021)
- Liu et al., *Swin Transformer V2* (CVPR 2022)
