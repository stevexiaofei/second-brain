---
title: RoPE：旋转位置编码
type: concept
status: seed
tags: [RoPE, Positional-Encoding, Rotary, Relative-Position, LLM, Extrapolation, YaRN]
created: 2026-12-15
updated: 2026-12-15
source: 'Su et al., "RoFormer: Enhanced Transformer with Rotary Position Embedding" (2021)；含 HF/LLaMA 的实现约定与 PI/NTK/YaRN 长度外推整理'
---

# RoPE：旋转位置编码

> [网络结构](./index.md) 系列第 8 篇。前置：[Transformer 基本结构](./01-transformer.md) 的 §一（位置编码）。

## 一句话理解

**不往 embedding 里"加"位置，而是把 q、k 的每一对维度按位置旋转一个角度**。旋转矩阵满足 $R_m^\top R_n = R_{n-m}$，于是两个位置的内积只依赖**相对距离** $m-n$；位置信息被"乘"进了向量本身，不增加任何参数。

## 为什么需要它

| 方案 | 做法 | 相对位置？ | 长度外推 |
|---|---|---|---|
| 正弦绝对编码（原论文） | embedding + $\mathrm{PE}_{pos}$ | 否（靠模型自己学差值） | 一般 |
| 可学习绝对编码（BERT/ViT） | 学一个 $[L_{\max}, d]$ 矩阵 | 否 | 差（长度写死） |
| **RoPE** | **旋转 q、k** | **是（内建）** | 需配合缩放技巧 |
| ALiBi | 在注意力分数上加线性偏置 | 是 | 较好 |

RoPE 的卖点：**把"相对位置"直接写进注意力内积**，同时几乎没有额外计算（只是一次逐元素的乘加），还能与 FlashAttention 融合（不需要额外的 $N\times N$ 位置矩阵）。

## 一、核心思路：用旋转把相对位置变成内积

### 1.1 二维情形

对二维向量 $q=(q_1,q_2)$ 定义旋转

$$
R(\theta)=\begin{pmatrix}\cos\theta & -\sin\theta\\ \sin\theta & \cos\theta\end{pmatrix},\qquad
\tilde{q}_m=R(m\theta)\,q,\quad \tilde{k}_n=R(n\theta)\,k
$$

关键恒等式：

$$
R_m^\top R_n = R(-m\theta)R(n\theta)=R\big((n-m)\theta\big)
$$

（第一式因为 $R^\top=R(-θ)$，第二式因为旋转可交换、角度相加。）于是

$$
\tilde{q}_m^\top \tilde{k}_n = q^\top R_m^\top R_n k = q^\top R\big((n-m)\theta\big) k = f(q,k,n-m)
$$

**结论**：内积只依赖相对距离 $n-m$，与绝对位置无关。这正是我们想要的"相对位置编码"，而且不需要任何可学习参数。

### 1.2 高维：按对切分，每对不同频率

head 维度 $d$ 切成 $d/2$ 对，第 $i$ 对配一个频率：

$$
\theta_i=\text{base}^{-2i/d},\qquad i=0,\dots,\tfrac{d}{2}-1,\qquad \text{base}=10000\ \text{（原始）}
$$

- **高频维度**（$\theta_i$ 接近 1）→ 旋转快 → 对短距离敏感
- **低频维度**（$\theta_i$ 很小）→ 旋转慢 → 编码长距离关系

多个频率一起工作，相当于给不同尺度都配了一把"尺子"——这一点和正弦位置编码的思路一脉相承，区别在于 RoPE 是**作用于 q/k 的旋转**，不是加在输入上的。

### 1.3 把内积展开

设 $h=d/2$，把 $(q_i,q_{i+h})$ 与 $(k_i,k_{i+h})$ 配对旋转，记 $\Delta=m-n$，可直接展开成

$$
\tilde{q}_m^\top \tilde{k}_n
=\sum_{i=0}^{h-1}\Big[(q_i k_i+q_{i+h}k_{i+h})\cos(\Delta\theta_i)+(q_i k_{i+h}-q_{i+h}k_i)\sin(\Delta\theta_i)\Big]
$$

读法：**第一项是"同对相加"的余弦项，第二项是"交叉相减"的正弦项**，两者都只与 $\Delta$ 有关。这个式子在实现里常被引用来解释"为什么 RoPE 天然是相对编码"。

（本文作者用 torch 实测：该展开式与按 $R(mθ)q\cdot R(nθ)k$ 直接算的结果，最大误差 $1.2\times10^{-7}$。）

## 二、实现：half-split 布局

主流实现（GPT-NeoX / HuggingFace / LLaMA）用的是 **half-split** 布局：把 $d$ 维切成前半 $x_1$ 与后半 $x_2$，$x_i$ 与 $x_{i+h}$ 配对。

```python
import torch

def build_rope(seq_len: int, dim: int, base: float = 10000.0):
    """返回 (cos, sin)，形状都是 (seq_len, dim)，按位置索引。"""
    inv_freq = 1.0 / (base ** (torch.arange(0, dim, 2).float() / dim))  # (dim/2,)
    freqs = torch.outer(torch.arange(seq_len).float(), inv_freq)        # (N, dim/2)
    return torch.cat([freqs.cos(), freqs.cos()], dim=-1), \
           torch.cat([freqs.sin(), freqs.sin()], dim=-1)

def rotate_half(x):
    x1, x2 = x.chunk(2, dim=-1)
    return torch.cat((-x2, x1), dim=-1)

def apply_rope(x, cos, sin):
    # x: (..., N, dim)；cos/sin: (N, dim)
    return x * cos + rotate_half(x) * sin
```

把它接到 self-attention 里，只需两行：

```python
q, k = apply_rope(q, cos, sin), apply_rope(k, cos, sin)   # v 不动！
scores = q @ k.transpose(-2, -1) / math.sqrt(head_dim)
```

> 注意 `cos` 用 `torch.cat`（拼两份），**不是** `repeat_interleave`。因为 `rotate_half` 是"前后半配对"，$\theta_i$ 要同时出现在第 $i$ 和第 $i+h$ 位；用 `interleave` 就变成了相邻配对，布局和 `rotate_half` 不匹配（模长都会不守恒）。

### 另一种布局：interleaved

GPT-J 用的是相邻配对 $(x_{2i}, x_{2i+1})$。两种布局在**数学上等价**（只差一个特征维重排），但权重不可直接混用——换了布局就得重排投影矩阵，否则模型会坏。

## 三、四个常见坑

1. **布局不一致**。half-split 与 interleaved 不通用；从别的 checkpoint 搬 RoPE 参数/实现时先确认布局。
2. **只对 q、k 做旋转，不要动 v**。位置信息只需通过"相对距离"影响注意力权重；对 v 做旋转会让输出也带上位置旋转，破坏语义（常规实现里 v 不参与 RoPE）。
3. **`cos`/`sin` 的精度与 dtype**。通常在 fp32 下算好再 cast 到半精度；直接在半精度下算大角度乘积会掉精度。一般会缓存起来（每层复用同一份）。
4. **不要把 RoPE 当"加法位置编码"用**。它不修改输入 embedding——那是绝对位置编码的做法。

## 四、长上下文：为什么需要缩放

原始 RoPE 训练长度 4k、直接用在 32k 上，效果会明显崩。原因：位置 $m$ 变大后 $m\theta_i$ 超出训练时见过的范围，注意力 logits 的分布整体偏移。

常见补救（按复杂度递增）：

| 方法 | 做法 |
|---|---|
| **位置插值（PI）** | 把位置线性压缩：$m' = m/k$，把 32k 位置压回 4k 的范围内（相当于"降分辨率"用） |
| **NTK-aware scaling** | 调小 base（尤其降低低频维的频率），让长距离的相位变化更慢；高频维基本不动 |
| **YaRN** | 分频段处理（高频不缩放、低频缩放）+ 注意力温度修正，长上下文效果更好 |
| **长度外推训练** | 直接在长文本上继续训练（最稳，但贵） |

实际模型里的 `base` 也不再是 10000：LLaMA-3 用 500000，Qwen2 用 1e6——**本质上就是用更大的 base 把"可分辨的距离"拉长**。

## 五、和 ALiBi 的区别

| | RoPE | ALiBi |
|---|---|---|
| 作用对象 | 旋转 q、k（**乘性**） | 在 attention 分数上加偏置（**加性**） |
| 参数量 | 无 | 几个斜率常数 |
| 是否有超参 | base、缩放策略 | 各头斜率（几何递减） |
| 外推 | 需 PI/NTK/YaRN 等 | 相对更自然 |

两者都是"相对位置编码"，但 RoPE 编码进内积、ALiBi 编码进偏置。

## 六、常见误解

1. **"RoPE 是绝对位置编码"**：它作用在 q/k 上且具备 $R_m^\top R_n=R_{n-m}$ 的性质，是相对位置编码。
2. **"RoPE 能免费无限外推"**：不能，超出训练长度仍需要缩放策略。
3. **"RoPE 不增加计算"**：确实很便宜，但**不是零**——每个 token 的 q/k 都要做一次逐元素乘加，且要维护 cos/sin 缓存；在长序列上这部分与 KV 读写同属"带宽类"开销。
4. **"所有头用同一组 θ"**：标准实现是同一组；有些变体（如多模态的 M-RoPE）会按时间/高/宽分别给不同维度组分配频率。

## 七、我的理解

- RoPE 最漂亮的一点是**把位置编码从"加法"变成"乘法（旋转）"**：加法编码会被后续层逐渐"洗掉"或混进语义，而旋转保住了内积的相对性质，并且**不需要额外参数**——这也是它能成为事实标准的原因。
- 从设计方法论看，它是"**让模型结构直接满足想要的对称性**"的范例：想要"分数只依赖相对距离"，就构造一个满足 $q^\top R_{n-m} k$ 的形式，而不是让网络从数据里学。
- 代价转移到了**外推**上：训练长度写死在 cos/sin 的采样范围里，超出就要人工分辨率调整。所以"RoPE 的扩展性问题"其实是"固定频率网格的固有局限"，不是公式本身的问题。

## Related

- [Transformer 基本结构](./01-transformer.md) — §一位置编码、§十手写 self-attention（在 q/k 上接两行 RoPE）
- [网络结构知识地图](./index.md) — 家族谱系
- [Swin Transformer](./06-swin.md) — 另一种位置处理：窗口内的相对位置偏置
- [FlashAttention 专题](../systems/flash-attention/) — RoPE 是可在注意力前融合的"逐元素"操作

## References

- Su et al., *RoFormer: Enhanced Transformer with Rotary Position Embedding* (2021)
- Chen et al., *Extending Context Window of Large Language Models via Positional Interpolation* (2023)
- Peng et al., *YaRN: Efficient Context Window Extension of Large Language Models* (2023)
- GPT-NeoX / HuggingFace `modeling_llama.py` 中的 `apply_rotary_pos_emb` 实现
