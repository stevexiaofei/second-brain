---
title: U-Net：编码-解码与跳跃连接
type: concept
status: seed
tags: [UNet, Encoder-Decoder, Skip-Connection, Segmentation, Multi-Scale, Diffusion-Backbone]
created: 2026-12-15
updated: 2026-12-15
source: 'Ronneberger et al., "U-Net: Convolutional Networks for Biomedical Image Segmentation" (MICCAI 2015)；含扩散模型改造版的结构整理'
---

# U-Net：编码-解码与跳跃连接

> [网络结构](./index.md) 系列第 5 篇。前置：[CNN 与 ResNet](./04-cnn-and-resnet.md)。

## 一句话理解

**先把分辨率压下去拿语义，再放回来拿位置，中间用跳跃连接把丢掉的细节直接接回来**。整体是个 U 形：左边编码器一路下采样，右边解码器一路上采样，同层之间横向连接。

## 为什么重要

- 图像分割的经典基线，也是医学影像至今的常客
- **它是扩散模型的事实标准主干**（DDPM / Latent Diffusion / Stable Diffusion 的 U-Net），[DiT](./03-dit.md) 干的正是"把这个主干换掉"
- "编码器提语义、解码器恢复空间、skip 补细节"这套范式，在检测（FPN）、超分、去噪里到处都是

## 一、结构：为什么是 U 形

```text
  输入                      编码器（下采样）                  解码器（上采样）
 ┌──────┐ ──conv──┐                                       ┌──conv── 输出
 │ H×W  │         ▼                                       ▲
 └──────┘      ┌──────┐    ┌──── skip concat ────┐        │
               │ H×W  │────┘                    └────► (H×W)
               └──┬───┘                              ▲
              pool│                                  │
                  ▼                              up-conv
               ┌──────┐    ┌──── skip concat ────┐   │
               │ H/2  │────┘                    └──►(H/2)
               └──┬───┘                              ▲
              pool│                                  │
                  ▼                              up-conv
               ┌──────┐                          ┌──────┐
               │ H/4  │ ──── bottleneck ────────► │ H/4  │
               └──────┘                          └──────┘
```

两个关键设计：

| 部件 | 作用 |
|---|---|
| **下采样（编码器）** | 逐步扩大感受野、提取语义；但分辨率下降，位置信息丢失 |
| **跳跃连接（skip）** | 把编码器同层的高分辨率特征**拼接**（concat）到解码器 → 拿回边缘/纹理等细节 |

**为什么是 concat 而不是相加**：卷积的语义是通道独立，concat 让后面 $1\times1$ 卷积自己决定"取多少语义、取多少细节"；相加更像先验地要求两者同分布。

## 二、原文的实现细节

- 两侧都是"两次 $3\times3$ 卷积 + ReLU"，无 padding（所以需要把编码器特征**裁剪**后再拼到解码器）
- 下采样：$2\times2$ max pooling，stride 2
- 上采样：$2\times2$ 反卷积（转置卷积），通道数减半
- 输出层 $1\times1$ 卷积映射到类别数
- 现代实现基本都改成 `same` padding，直接 concat，省掉裁剪

## 三、扩散模型里的 U-Net 改造

从 DDPM 到 Stable Diffusion，U-Net 主干被加了三样东西：

| 改造 | 目的 |
|---|---|
| **时间步嵌入注入**（scale/shift 或相加），后期用 FiLM / adaLN 之类调制 | 让网络知道"现在去噪到第几步" |
| **自注意力层**（常放在低分辨率的瓶颈处） | 补全局建模，同时因为分辨率低，$O(n^2)$ 可以接受 |
| **条件注入**（类别 embedding 相加 / 文本走 cross-attention） | 可控生成 |

Stable Diffusion 的细节：GroupNorm + SiLU、ResBlock + Attention 的堆叠、$4\times$ 下采样。这些选择正是 [DiT](./03-dit.md) 里"adaLN-Zero 替代何种条件注入"要对比的对象。

## 四、U-Net 与 FPN 的区别

两者长得很像（都是"自顶向下 + 横向连接"），但目的不同：

| | U-Net | FPN（Feature Pyramid Network） |
|---|---|---|
| 目标 | **像素级输出**（分割/去噪），最终回到原分辨率 | **多尺度检测**，输出好几个尺度的特征图 |
| 跳跃连接 | concat 后继续上采样 | 上采样后**相加**，每层输出给不同大小的检测头 |
| 场景 | 分割、生成 | 目标检测（Faster R-CNN / RetinaNet 等） |

## 五、主要变体

- **ResUNet**：残差块替换普通卷积块
- **Attention U-Net**：在 skip 上加门控注意力，抑制无关区域
- **ConvNeXt-UNet**：用 ConvNeXt block 做编解码器
- **DiT / MMDiT**：直接不再用 U-Net（见 [03](./03-dit.md)）

## 六、常见误解

1. **"U-Net 是纯卷积、没有全局建模"**：原版确实如此；扩散版 U-Net 在瓶颈加了 attention。
2. **"skip 只是把信息抄过去"**：它还提供了**梯度直通路径**，让编码器深层更容易训。
3. **"上采样一定要转置卷积"**：现代常用 `nearest/bilinear + conv`，避免转置卷积的棋盘伪影。

## 我的理解

- U-Net 的贡献是一个**把"语义"与"位置"解耦再融合**的模板：下采样负责"这是什么"，skip 负责"在哪里"。
- 它和 ResNet 是同一个思想的两个变体：**给信息留一条捷径**（ResNet 是相加，U-Net 是拼接）。
- 架构上的一个教训：DiT 用 Transformer 替换 U-Net 能扩展得更好，但 U-Net 的**多尺度 + 局部先验**仍让小数据场景占优——这也是为什么很多图像/视频生成到今天还是"U-Net 变体 + 注意力"的混合体。

## Related

- [CNN 与 ResNet](./04-cnn-and-resnet.md) — 卷积与残差
- [DiT：把扩散主干换成 Transformer](./03-dit.md) — U-Net 的替代者
- [Diffusion Models](../foundations/diffusion/) — 扩散过程与采样
- [网络结构知识地图](./index.md) — 家族谱系

## References

- Ronneberger et al., *U-Net: Convolutional Networks for Biomedical Image Segmentation* (MICCAI 2015)
- Ho et al., *Denoising Diffusion Probabilistic Models* (NeurIPS 2020) — DDPM 的 U-Net 主干
- Rombach et al., *Latent Diffusion Models* (CVPR 2022) — Stable Diffusion 的 U-Net 细节
- Lin et al., *Feature Pyramid Networks for Object Detection* (CVPR 2017) — 与 FPN 的对照
