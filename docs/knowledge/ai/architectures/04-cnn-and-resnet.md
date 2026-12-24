---
title: CNN 与 ResNet：局部卷积与残差连接
type: concept
status: seed
tags: [CNN, ResNet, Convolution, Residual, BatchNorm, Depthwise-Separable, Backbone]
created: 2026-12-15
updated: 2026-12-15
source: He et al., "Deep Residual Learning for Image Recognition" (CVPR 2016)；LeCun 卷积网络与 BatchNorm / MobileNet / ConvNeXt 的整理
---

# CNN 与 ResNet

> [网络结构](./index.md) 系列第 4 篇。与 [ViT](./02-vit.md) 对照阅读：一个靠强先验、一个靠数据。

## 一句话理解

**卷积 = 局部连接 + 权重共享**，用很小的参数量换平移等变与高样本效率；**ResNet = 在卷积旁加一条恒等捷径**，让"网络可以无痛堆深"从口号变成工程现实。

## 为什么还要学它

1. 它是视觉 backbone 的**默认起点**：数据量不大时，CNN 常常还是更优解
2. **残差连接**这个发明已经进入 Transformer / DiT，是跨架构的通用组件
3. BatchNorm、深度可分离卷积这些零件，理解后看任何现代网络都不陌生

## 一、卷积在做什么

### 1.1 三个性质

| 性质 | 含义 | 带来的好处 |
|---|---|---|
| 局部连接 | 每个输出只看一个 $k\times k$ 邻域 | 参数少，符合图像的局部相关性 |
| 权重共享 | 同一个卷积核在整张图上滑动 | 平移等变；参数量与图像大小无关 |
| 层次堆叠 | 层数越深，感受野越大 | 浅层看边缘/纹理，深层看部件/物体 |

参数量：一个 $k\times k\times C_{in}\times C_{out}$ 的卷积核共 $k^2 C_{in}C_{out}$ 个参数，与特征图大小无关。

输出尺寸（same/valid 都适用）：

$$
H_{out}=\left\lfloor\frac{H_{in}+2p-k}{s}\right\rfloor+1
$$

**感受野**：连续堆 $L$ 层 $3\times3$ 卷积，感受野约为 $2L+1$。所以"看得更远"是靠深度换来的——这也解释了 ViT 那句话：全局注意力直接把这条路径压成 1 跳。

### 1.2 池化与下采样

`MaxPool 2×2`（或 stride=2 的卷积）把分辨率减半、通道不加倍，代价是关键细节的丢失——这正是 [U-Net](./05-unet.md) 要用跳跃连接补回来的东西。

## 二、ResNet 解决的是什么问题

### 2.1 退化问题

不是过拟合：**更深的网络在训练集上的误差反而更高**。理论上深层网络只要"多出来的层学恒等映射"就至少不差——但让几十层卷积精确地学出恒等映射，用梯度下降很难。

### 2.2 残差块

$$
y = \mathcal{F}(x) + x
$$

既然"学恒等映射"难，那就把目标改成"学**残差** $\mathcal{F}$"：如果这一层不需要干活，只要把权重压到 0 就行，比精确凑出恒等映射容易得多。

三种解释（都成立，侧重不同）：

| 视角 | 解释 |
|---|---|
| 优化 | 学习 $\mathcal{F}$ 比学习恒等映射更容易；参数初始化为 0 即退化为恒等 |
| 梯度 | 反向传播有直连分支，梯度不被逐层衰减（和 Transformer 的残差动机相同） |
| 集成 | 可以看成很多浅层网络的集成，深度换来的是"隐式集成" |

### 2.3 Bottleneck 块

ResNet-50 起来用的是三层结构：

```text
1×1 降维 → 3×3 卷积 → 1×1 升维，再与输入相加
```

为什么用 1×1：主要计算量在 3×3 卷积上，先用 1×1 把通道压到 1/4，3×3 的代价就降到 1/4，速度快很多、精度损失很小。**"用低维瓶颈省算力"**后来也被 Transformer 的 FFN、注意力里的低秩近似反复使用。

## 三、BatchNorm

对每个通道，在 batch 维度上做归一化，再做可学习的缩放/平移：

$$
\hat{x}=\frac{x-\mu_B}{\sqrt{\sigma_B^2+\epsilon}},\qquad y=\gamma\hat{x}+\beta
$$

- 训练时用 batch 统计，推理时用累积的 running mean/var
- 作用：稳定训练、允许更大学习率，让深层网络易训
- 与 LayerNorm 的差别：BN 沿 **batch** 归一化（依赖 batch 组成为、变长序列不好用），LN 沿**特征**归一化（与 batch 无关）——所以 Transformer 用 LN

## 四、现代变体与"卷积还没死"

| 变体 | 贡献 |
|---|---|
| **ResNeXt** | 分组卷积：多路并行的同质分支，等价于"更宽的瓶颈" |
| **DenseNet** | 每层都连到后面所有层（dense connection） |
| **MobileNet** | **深度可分离卷积**：depthwise（每个通道单独卷积）+ pointwise（1×1 混通道），计算量降到约 $1/C_{out}+1/k^2$ 比例 |
| **EfficientNet** | 复合缩放：深度/宽度/分辨率一起按比例放大 |
| **ConvNeXt** | 拿 Transformer 的"现代化配方"改造 ResNet：大核 $7\times7$、GELU、LayerNorm、更少的激活与归一化——性能追平同规模 Swin（见 [Swin](./06-swin.md)） |

## 五、什么时候仍该用 CNN

- **数据量小**（几千到几万张）：卷积先验是免费的，ViT 往往要更多数据
- **延迟/算力受限**：MobileNet / 深度可分离卷积的开销远低于注意力
- **需要多尺度、密集预测**：CNN 的层次化特征天然适合检测/分割

## 六、常见误解

1. **"卷积只能看局部"**：堆深之后感受野覆盖全图，CNN 一样能做全局建模（只是代价是深度）。
2. **"ResNet 强在残差"**：BN + 残差 + 足够深的组合；单独去掉任一个都会明显变差。
3. **"深度可分离卷积等价于普通卷积"**：它分离了空间与通道混合，表达能力有损失，需要靠宽度补偿。

## 我的理解

- ResNet 的真正贡献是**把"深度"变成可优化的对象**：残差块让网络层数从"敏感参数"变成"可无痛增加的资源"，这类思路（让多出来的层从恒等开始）后来以"零初始化残差分支"的形式反复出现在 Transformer 初始化里。
- CNN 与 ViT 不是替代关系而是**先验与数据的置换**：数据多到一定程度，手工先验就是上限；数据不足时，先验就是救命。

## Related

- [网络结构知识地图](./index.md) — 家族谱系与选型
- [ViT](./02-vit.md) — 用数据换先验的那条路
- [U-Net](./05-unet.md) — 卷积在"编码-解码 + 跳跃连接"上的典型形态
- [Swin](./06-swin.md) — 把 CNN 的层次化思想搬回 Transformer
- [Transformer 基本结构](./01-transformer.md) — 同样用了残差连接

## References

- He et al., *Deep Residual Learning for Image Recognition* (CVPR 2016)
- Ioffe & Szegedy, *Batch Normalization* (ICML 2015)
- Howard et al., *MobileNets* (2017)
- Liu et al., *A ConvNet for the 2020s (ConvNeXt)* (CVPR 2022)
