---
title: Transformer 基本结构
type: concept
status: seed
tags: [Transformer, Attention, Self-Attention, Multi-Head, Positional-Encoding, Encoder, Decoder]
created: 2026-12-15
updated: 2026-12-15
source: Vaswani et al., "Attention Is All You Need" (NeurIPS 2017) + 现代实现（Pre-LN / RoPE / SwiGLU）的差异整理
---

# Transformer 基本结构

> [网络结构](./index.md) 系列第 1 篇。后面 [ViT](./02-vit.md) 与 [DiT](./03-dit.md) 都是"把 Transformer 直接用到另一种数据上"，骨架都来自这里。

## 一句话理解

**去掉循环，让任意两个位置之间直接建立联系**：每个 token 拿自己的 query 去和所有 token 的 key 匹配，按匹配度加权聚合它们的 value。

- 好处：长距离依赖的路径长度从 $O(n)$ 变成 $O(1)$，且训练时整条序列可以并行算
- 代价：注意力矩阵是 $n\times n$，复杂度 $O(n^2)$

## 为什么它成了通用骨架

| | RNN / LSTM | Transformer |
|---|---|---|
| 任意两位置的距离 | $O(n)$ 步 | **1 跳** |
| 训练并行度 | 时间维必须串行 | 序列维完全并行 |
| 梯度长程传播 | 容易衰减 | 残差 + 直连，路径短 |

对视觉、音频、扩散这类"输入本来就能一次拿到整段"的任务，**可并行**这一条几乎决定了胜局。

## 整体结构

```text
           Encoder（原文 N=6 层）                 Decoder（原文 N=6 层）
   ┌──────────────────────────────┐      ┌──────────────────────────────────────┐
   │  ┌ Multi-Head Self-Attention ┐│      │  ┌ Masked Multi-Head Attention ────┐  │
   │  │  + 残差 & LayerNorm        ││      │  │  + 残差 & LayerNorm             │  │
   │  └────────────────────────────┘│      │  └────────────────────────────────┘  │
   │  ┌ Feed Forward (MLP) ────────┐│      │  ┌ Cross-Attention（Q 来自解码器，│  │
   │  │  + 残差 & LayerNorm        ││  ──► │  │ K/V 来自 Encoder）+ 残差 & LN   │  │
   │  └────────────────────────────┘│      │  └────────────────────────────────┘  │
   └──────────────────────────────┘      │  ┌ Feed Forward + 残差 & LN ───────┐  │
                                          │  └────────────────────────────────┘  │
                                          └──────────────────────────────────────┘
```

原文是 **Encoder-Decoder**（机器翻译）。现代主流其实是它的两个半边：

- **Encoder-only**：BERT、[ViT](./02-vit.md)
- **Decoder-only**：GPT 系列、[DiT](./03-dit.md) 的 block

## 一、输入与位置编码

输入 token 先查表得到 embedding，再加**位置编码**：

$$
\mathrm{PE}_{(pos,2i)}=\sin\!\left(\frac{pos}{10000^{2i/d}}\right),\qquad
\mathrm{PE}_{(pos,2i+1)}=\cos\!\left(\frac{pos}{10000^{2i/d}}\right)
$$

**为什么必须有位置编码**：注意力对输入顺序是**置换不变**的——把 token 打乱，每个 token 得到的加权和只是换了个位置，内容完全一样。不加位置信息，模型就不知道"谁在前谁在后"。

现代做法：

- **可学习位置嵌入**（BERT、ViT）：直接用一个可训练矩阵，简单、但长度固定
- **[RoPE（旋转位置编码）](./08-rope.md)**：把相对位置编码进 Q/K 的旋转，长度可外推，是今天 LLM 的默认选择（详见专题笔记）
- **ALiBi**：给注意力分数加一个与距离成比例的偏置

## 二、缩放点积注意力

$$
\mathrm{Attention}(Q,K,V)=\mathrm{softmax}\!\left(\frac{QK^{\top}}{\sqrt{d_k}}\right)V
$$

三步：

1. $QK^{\top}$ 算出每个 query 对每个 key 的相似度
2. 除以 $\sqrt{d_k}$，再按行 softmax 得到权重
3. 用权重对所有 value 做加权和

**为什么要除以 $\sqrt{d_k}$**：若 $q,k$ 各分量独立、均值 0 方差 1，则点积的方差是 $d_k$。$d_k$ 大时点积幅度大，softmax 会被推到饱和区（几乎 one-hot），梯度趋近 0；除以 $\sqrt{d_k}$ 把方差拉回 1。

## 三、多头注意力

$$
\mathrm{MultiHead}(Q,K,V)=\mathrm{Concat}(\mathrm{head}_1,\dots,\mathrm{head}_h)W^O,
\qquad \mathrm{head}_i=\mathrm{Attention}(QW_i^Q,KW_i^K,VW_i^V)
$$

原文 $d_{\text{model}}=512$、$h=8$、每个头 $d_k=d_v=64$，即**总维度不变、切成多份**，所以多头几乎不增加计算量。

为什么要多头：让不同头在不同的子空间里关注不同类型的关系（一个看语法邻近、一个看指代、一个看句法依赖……）。它和"KV 头共享"的谱系（MQA/GQA/MLA）是两条正交的轴，后者见 [Attention 头变体](../attention-head-variants.md)。

## 四、前馈网络（FFN）

$$
\mathrm{FFN}(x)=\max(0,\;xW_1+b_1)W_2+b_2
$$

原文中间维 $d_{ff}=2048=4d_{\text{model}}$，是"升维 → 激活 → 降维"的两层 MLP。

### 为什么先升维再降维

**前提：中间必须夹非线性**。没有激活函数时，两层相乘 $W_2W_1$ 仍是一个 $d\times d$ 矩阵（秩 $\le d$），先升到 $4d$ 再降回来与一层线性变换等价。

在有非线性的前提下，升维有三层理由：

| 视角 | 解释 |
|---|---|
| 表达能力 | 中间宽 $d_{ff}$ 决定能组合出多少个非线性单元；过窄等于给特征空间加了个瓶颈（bottleneck） |
| 几何 | 先展开到高维、再投影回来，类似 kernel 方法：低维中非线性可分的问题在高维更容易被线性切开 |
| 记忆容量 | 见下：FFN 可看成键值记忆，$d_{ff}$ 就是"槽位数" |

**"键值记忆"视角**（Geva et al., 2021）：

- $W_1$ 的每一行 ≈ 一个 **key**（模式探测器）：输入是否呈现某种模式
- $W_2$ 的每一列 ≈ 对应的 **value**：该模式被触发时往残差流里写回什么

于是 $d_{ff}$ 越大，可存放的"事实 / 模式"越多。这也解释了参数占比：$d_{ff}=4d$ 时 FFN 有 $8d^2$ 参数，而 QKV+O 一共只有 $4d^2$ —— **FFN 通常比注意力更占参数**。

**与注意力的分工**：

| 子层 | 混合谁 | 作用 |
|---|---|---|
| Attention | token 之间 | 在序列维搬运信息（token mixing） |
| FFN | 每个 token 内部（通道之间） | 逐 token 的非线性变换与记忆查询（channel mixing） |

**那为什么还要降回来**：残差流宽度恒为 $d$，每层都要算 $x+\mathrm{SubLayer}(x)$，输出必须同维才能相加、才能喂给下一层 attention。升维只是中间工作区。

**为什么是 4 倍**：原始论文的经验值（$d_{\text{model}}=512,\ d_{ff}=2048$），没有理论最优；经验上 FFN 与注意力参数比约 $2:1$ 效果较好。要继续扩容量，现代做法除了加宽，还有 [MoE：把单个 FFN 换成多个专家](../systems/parallelism/expert-parallel-moe.md)。

> 面试可背三句：中间必须夹非线性，否则两层线性等价于一层；升维给非线性提供展开空间（更多模式检测器 / 记忆槽），降维是为了回到统一的残差流宽度；4 倍是经验值。

### 现代常见替换

- 激活从 ReLU 改成 **GELU**（BERT/GPT）
- 门控线性单元 **SwiGLU**：$(\mathrm{Swish}(xW_1)\odot xW_3)W_2$，为了保持参数量会把中间维缩到 $\frac{2}{3}d_{ff}$

> 所以"Transformer 很贵"不只是 $O(n^2)$ 的注意力——FFN 逐 token 的 $O(n d^2)$ 同样是大头。

## 五、残差连接与 LayerNorm

每个子层外面都包一层残差：

$$
x \leftarrow x + \mathrm{SubLayer}(\mathrm{LN}(x)) \quad\text{（Pre-LN）}
$$

- **Post-LN**（原文）：$\mathrm{LN}(x + \mathrm{SubLayer}(x))$，训练不稳定，需要小心 warmup
- **Pre-LN**（现代默认）：先归一化再进子层，残差主路保持干净，深层更容易训

另外，Transformer 用 **LayerNorm（同一 token 内跨特征归一化）** 而不是 BatchNorm：序列长度可变、batch 内统计不稳定，按 token 归一化与 batch 无关。

## 六、Encoder 与 Decoder 的差别

| 结构 | 做什么 | 掩码 |
|---|---|---|
| Self-Attention（Encoder） | 每个位置看全序列 | 无 |
| **Masked** Self-Attention（Decoder） | 每个位置只看自己和之前 | 上三角置 $-\infty$ |
| Cross-Attention | Q 来自解码器，K/V 来自编码器 | 无 |

Decoder 的因果掩码是自回归生成的基石：第 $t$ 个位置的输出不能依赖第 $t+1$ 个位置。

## 七、复杂度

设序列长度 $n$、模型维度 $d$：

| 操作 | 复杂度 |
|---|---|
| Self-Attention | $O(n^2 d)$ 计算，$O(n^2)$ 中间矩阵 |
| FFN | $O(n d^2)$ |
| 逐位置 | $O(n d)$ |

结论：**短序列时 FFN 是主要开销；序列一长，$n^2$ 的注意力迅速变成瓶颈**。这催生了两条路线：省显存/少 HBM 读写的 kernel（见 [FlashAttention 专题](../systems/flash-attention/)）和降低复杂度的稀疏/线性注意力。

## 八、原始论文的关键超参

| 项 | 值 |
|---|---|
| $d_{\text{model}}$ | 512 |
| 头数 $h$ | 8（每头 $d_k=d_v=64$） |
| Encoder/Decoder 层数 $N$ | 6 |
| $d_{ff}$ | 2048 |
| dropout | 0.1 |
| label smoothing | 0.1 |
| 学习率调度 | warmup 4000 步后按 $1/\sqrt{\text{step}}$ 衰减 |

## 九、几个常见误解

1. **"attention 权重能解释模型看哪里"**：它只是当前层的相关性分数，多层多次的非线性叠加后并不直接等于"因果重要性"。
2. **"位置编码可有可无"**：去掉它，模型对 token 顺序完全不敏感（输出对重排不变）。
3. **"多头就是多倍算力"**：总维度不变，切分后计算量基本不变，只是把"一种相似度"变成"多种相似度"。
4. **"$O(n^2)$ 是 Transformer 的根本缺陷"**：对绝大多数实际长度，FFN 才是计算大头；$n^2$ 首先打崩的是**显存**。

## 十、用 PyTorch 手写 self-attention（面试高频）

### 10.1 最小版本：单头

```python
import math

def attention(q, k, v, keep_mask=None):
    """q,k,v: (B, H, N, d)；keep_mask 可广播到 (B,H,N,N) 的 bool，True = 允许被注意"""
    scores = q @ k.transpose(-2, -1) / math.sqrt(q.size(-1))
    if keep_mask is not None:
        scores = scores.masked_fill(~keep_mask, float("-inf"))
    attn = scores.softmax(dim=-1)
    return attn @ v
```

### 10.2 多头版本（含 mask）

```python
import math
import torch
import torch.nn as nn
import torch.nn.functional as F


class MultiHeadSelfAttention(nn.Module):
    def __init__(self, d_model: int, num_heads: int, dropout: float = 0.0):
        super().__init__()
        assert d_model % num_heads == 0, "d_model 必须能被 num_heads 整除"
        self.num_heads = num_heads
        self.head_dim = d_model // num_heads
        self.qkv = nn.Linear(d_model, 3 * d_model, bias=False)  # 一次算完 q,k,v
        self.proj = nn.Linear(d_model, d_model, bias=False)
        self.dropout = dropout

    def forward(self, x, keep_mask=None):
        # x: (B, N, D)；keep_mask: (B,1,1,N) 或 (B,1,N,N) 的 bool，True = 允许被注意
        B, N, D = x.shape
        qkv = self.qkv(x).view(B, N, 3, self.num_heads, self.head_dim)
        qkv = qkv.permute(2, 0, 3, 1, 4)                 # (3, B, H, N, d)
        q, k, v = qkv[0], qkv[1], qkv[2]

        scores = q @ k.transpose(-2, -1) / math.sqrt(self.head_dim)   # (B, H, N, N)
        if keep_mask is not None:
            scores = scores.masked_fill(~keep_mask, float("-inf"))
        attn = scores.softmax(dim=-1)
        attn = F.dropout(attn, p=self.dropout, training=self.training)

        out = attn @ v                                   # (B, H, N, d)
        out = out.transpose(1, 2).contiguous().view(B, N, D)  # 拼回多头
        return self.proj(out)
```

### 10.3 两种 mask 怎么合

```python
N = x.size(1)
causal = torch.tril(torch.ones(N, N, dtype=torch.bool)).view(1, 1, N, N)  # 下三角

# padding mask：True = 有效 token
pad = (input_ids != pad_id)                    # (B, N)
keep = causal & pad.view(B, 1, 1, N)           # 广播成 (B, 1, N, N)
out = mha(x, keep)
```

### 10.4 会被追问的 6 个点

| 追问 | 回答 |
|---|---|
| 为什么除以 $\sqrt{d_k}$ | 见本文 §二：点积方差是 $d_k$，不缩放会让 softmax 饱和 |
| mask 为什么用 $-\infty$ 不用 $-10^9$ | 只有 $e^{-\infty}=0$ 才能让权重精确归零；$-10^9$ 在 fp16 下可能溢出，数值上也仍有细小残留。代价是整行被 mask 时 softmax 出 NaN，需要给无效行兜底 |
| dropout 加在哪 | 加在**注意力权重**上（softmax 之后），不是加在 $q,k,v$ 上 |
| 参数量是多少 | 无 bias 时 $W_Q,W_K,W_V,W_O$ 共 $4d^2$；$d=512$ 时 $4\times512^2=1{,}048{,}576$，**与头数无关**（多头是切分不是复制） |
| 为什么是 `view` 再 `permute` | `d_model` 在内存中连续，先 `view(B,N,H,d)` 再 permute，每个 head 才拿到连续的一段通道；直接 `reshape(B,H,N,d)` 会把 token 维混进 head 维，结果错 |
| 生产里为什么还用 SDPA | `F.scaled_dot_product_attention` 会自动选 FlashAttention / memory-efficient 内核，省显存更快；手写版用于面试与理解，数值上应一致 |

### 10.5 自测：和官方实现对拍

```python
torch.manual_seed(0)
B, N, D, H = 2, 5, 8, 2
x = torch.randn(B, N, D)
mha = MultiHeadSelfAttention(D, H).eval()

q, k, v = mha.qkv(x).chunk(3, dim=-1)
split = lambda t: t.view(B, N, H, D // H).permute(0, 2, 1, 3)  # 参考实现这里也要 view+permute
q, k, v = map(split, (q, k, v))

ref = F.scaled_dot_product_attention(q, k, v, is_causal=True)
ref = ref.transpose(1, 2).contiguous().view(B, N, D)

causal = torch.tril(torch.ones(N, N, dtype=torch.bool)).view(1, 1, N, N)
out = mha(x, causal)
print((mha.proj(ref) - out).abs().max().item())   # 约 4e-8
```

实测三种配置（无 mask / causal / causal + padding）与 `F.scaled_dot_product_attention` 的最大误差都在 $10^{-8}$ 量级。

### 10.6 最容易写错的 5 处

1. **头维度切错**：`reshape(B,H,N,d)` 与 `view(B,N,H,d).permute(0,2,1,3)` 不等价（写对拍时先踩的就是这个）。
2. **mask 方向反了**：生态里存在两种约定——"True = 允许参与"（`scaled_dot_product_attention`）与"True = 被屏蔽"；写之前先声明约定。
3. **忘记 `contiguous()` 就 `view`**：`transpose` 之后内存不连续，直接 `view` 会报错。
4. **整行被 mask 得到 NaN**：padding 把某行全遮住时出现，生产实现会给无效行留一个可见位置。
5. **scale 用错维度**：除的是 `head_dim` 的平方根，不是 `d_model`。

### 10.7 面试还可以补一句

```python
out = F.scaled_dot_product_attention(q, k, v, attn_mask=keep, is_causal=True)
```

即"手写是为了说明原理；工程里用这个融合实现，它等价于上面的三步但不会把 $N\times N$ 的注意力矩阵落到显存"——这句正好接上 [FlashAttention 专题](../systems/flash-attention/)。

## 我的理解

- Transformer 的本质是**把"信息交互"从固定邻域解放出来**：RNN 是顺序交互，CNN 是局部交互，attention 是"按内容寻址的全局交互"。
- 它最大的工程优点是**结构极简**：只有三个原语（attention、FFN、residual/LN），这让它极容易堆深、极容易做并行切分、也极容易挪到别的模态上——这就是 ViT 与 DiT 能成立的前提。
- 代价也很集中：**平方复杂度**和**没有内置的局部性先验**（后者在数据不足时是缺点，见 [ViT](./02-vit.md)）。

## Related

- [网络结构知识地图](./index.md) — 本系列主线与相邻架构
- [ViT：把 Transformer 用到图像上](./02-vit.md) — 用 patch 当 token
- [DiT：把扩散模型的主干换成 Transformer](./03-dit.md) — Decoder-only + 条件注入
- [Attention 头变体：MHA / MQA / GQA / MLA](../attention-head-variants.md) — KV 头共享这一维度上的演化
- [FlashAttention 专题](../systems/flash-attention/) — 同一个注意力公式在 GPU 上怎么算得快
- [AI 开源项目源码精读指南](../systems/ai-open-source-source-reading.md) — 想读实现可从这里入手

## References

- Vaswani et al., *Attention Is All You Need* (NeurIPS 2017)
- Jay Alammar, *The Illustrated Transformer*
- 位置编码演进：RoPE（Su et al., 2021）、ALiBi（Press et al., 2022）
- 归一化位置：*On Layer Normalization in the Transformer Architecture*（Pre-LN 的动机）
- FFN 作为键值记忆：Geva et al., *Transformer Feed-Forward Layers Are Key-Value Memories* (EMNLP 2021)
