---
title: 多任务加权与数值稳定性
type: concept
status: growing
tags: [Loss, MultiTask, LossWeighting, AMP, NumericalStability, GradientAccumulation]
created: 2026-12-17
updated: 2026-12-17
---

# 多任务加权与数值稳定性

> [Loss 专题](./index.md) 第 5 篇。前四篇讲公式，这一篇讲**公式之外那些让训练崩掉的事**：权重、归约、精度、累积。

## 一句话理解

一个 loss 的"数值"和它的"梯度贡献"是两件事。多任务训练里真正需要平衡的是**梯度量级**，而不是 loss 数值；而数值稳定性问题几乎全部来自"不该在低精度下做的运算"。

## 一、多任务加权：问题在哪

总损失是加权和：

$$
L=\sum_{t} w_t L_t
$$

朴素做法（所有 $w_t=1$）失败的原因：不同任务的 loss 量级和梯度量级往往差一两个数量级。

- 分类项（focal）量级约 $10^{-1}$
- 回归项（L1，像素单位）量级可能 $10^{1}$
- IoU 项量级 $10^{-1}$
- KL 项在训练初期可能 $10^{2}$

**loss 数值大不等于梯度大**（比如 L1 的梯度是常数 1），**loss 数值小也不等于梯度小**。所以按 loss 比例手工调权重，本身就是个错位的启发式。

### 手工权重（baseline，永远先做这个）

在 config 里显式写出每个任务的权重，并把它们当作**第一等超参**记录。任何"自适应加权"方法的收益都应该和一组调好的手工权重比较，否则涨点归因不清。

### Uncertainty Weighting（Kendall et al.）

假设每个任务的输出是高斯，方差 $\sigma_t$ 未知且可学习：

$$
L=\sum_t \left(\frac{1}{2\sigma_t^2}L_t+\log\sigma_t\right)
$$

用 $s_t=\log\sigma_t^2$ 参数化（保证正性）：

$$
L=\sum_t \left(\frac{1}{2}e^{-s_t}L_t+\frac{1}{2}s_t\right)
$$

**它学到的是什么**：$L_t$ 大（任务噪声大 / 难）时 $s_t$ 增大，权重 $e^{-s_t}$ 自动下降。直观是"难任务先别管"。

**它的失败模式**（必须知道）：这个机制**会主动降低难任务的权重**，如果难任务恰恰是你最想优化的（比如小目标、长尾类别），它会把这个任务"优化掉"。所以它适合"辅助任务拖后腿"的场景，不适合"主任务难"的场景。

### GradNorm

不做 loss 加权，而是**归一化各任务对共享层的梯度范数**：

1. 计算每个任务对共享参数的梯度范数 $G_t$
2. 以初始值为基准，定义目标相对训练速度 $\tilde G_t=G_t\cdot r_t^{\alpha}$（$r_t$ 是当前 loss 与初始 loss 之比）
3. 用梯度平衡 loss 反传求 $w_t$

代价是要多算一次梯度，实现复杂、显存开销大，实践中很少用于大规模训练。

### PCGrad：解决梯度冲突

两个任务的梯度方向夹角 $>90^\circ$ 时互相抵消。PCGrad 的做法：若 $g_i\cdot g_j<0$，把 $g_i$ 投影到 $g_j$ 的法平面上：

$$
g_i\leftarrow g_i-\frac{g_i\cdot g_j}{\lVert g_j\rVert^2}g_j
$$

它不调权重，而是保证"没有任务因为冲突而完全不动"。代价是任务数 $T$ 时要做 $O(T^2)$ 次投影。

### 选型建议

| 场景 | 建议 |
|---|---|
| 任务数 ≤ 3、量级可控 | 手工权重，认真调 |
| 有一个明显"辅助"任务 | Uncertainty Weighting（但要观察主任务是否被降权） |
| 任务间确实冲突（一个涨一个跌） | PCGrad / 梯度手术 |
| 大规模训练（>10B 参数） | 手工权重 + 分阶段训练，别用自适应方法 |

**分阶段训练**是最被低估的方案：先训主任务几个 epoch，再联合训练，比任何动态加权都稳定。

## 二、`reduction` 语义

PyTorch 默认 `reduction="mean"`，但 `mean` 在不同 API 上语义不同：

| API | `mean` 的分母 |
|---|---|
| `F.mse_loss` | 元素总数（含通道、空间） |
| `F.cross_entropy` | 样本数（batch），**不含** `ignore_index` 的位置 |
| `F.nll_loss` | 同上 |
| `F.binary_cross_entropy` | 元素总数 |

**跨卡陷阱**：各卡样本数相同但有效 token 数不同（变长序列、不同数量目标框）时，各卡先 `mean` 再 all-reduce 平均，等于给"有效样本少的卡"更高权重。

注意 **DDP 只对梯度求平均，不会帮你把分子分母分别求和**。如果每张卡各自算 `当地 sum / 当地 count` 再交给 DDP 平均，得到的仍然是个"平均的平均"，不是全局的 `sum/count`。正确做法是先把分子分母各自 all-reduce 到全局量，再做一次除法：

```python
loss_sum = F.cross_entropy(logits, target, reduction="sum", ignore_index=-100)
count = (target != -100).sum().float()

# 把分子分母分别聚合成全局量，再除一次
torch.distributed.all_reduce(loss_sum, op=torch.distributed.ReduceOp.SUM)
torch.distributed.all_reduce(count, op=torch.distributed.ReduceOp.SUM)
loss = loss_sum / count.clamp(min=1.0)
```

这样每张卡上的 loss 标量都等于全局 `sum/count`，DDP 再对梯度求平均时，得到的就是"全局均值 loss 对本地参数的梯度"，语义正确。只在"各卡结构完全相同（样本数、有效 token 数都一致）"时才可以直接用 `mean`。

另一种等价写法是 mmdet / detectron2 的做法：各卡只算本地 `sum`，把 `num_pos` 这类分母用 `all_reduce` 求全局值，然后用 `loss_sum / global_count` 的缩放系数调整——本质与上面一致。

## 三、混合精度（AMP）

### 必须在 fp32 里做的运算

| 运算 | 原因 |
|---|---|
| 任意 loss 的最终求和/归约 | fp16 累加 4096 个 $0.01$ 就会明显丢精度 |
| 回归 loss 的平方 | $e>256$ 时 $e^2$ 溢出 |
| softmax 之前的 logits（部分实现） | 极端值溢出 |
| 归一化统计量（mean/var） | 累计误差大 |

写法：

```python
from torch.amp import autocast

with autocast(device_type="cuda", dtype=torch.float16):
    out = model(x)                    # 前向走半精度

# 退出 autocast，loss 在 fp32 算
loss = criterion(out.float(), target.float())
```

autocast 的 fp32 白名单里已经包含 `cross_entropy`、`nll_loss`、`l1_loss`、`binary_cross_entropy_with_logits`、`kl_div`、`log_softmax`、`sum` 等算子，所以这些内置 loss 在 autocast 下通常是安全的。但 **`mse_loss` 不在白名单里**（会按 fp16 算），而且**自定义 loss（focal、Dice、DFL）完全不受 autocast 保护**——这两类都要显式 `.float()`。

### GradScaler 与 loss 的关系

fp16 的梯度下溢靠 `GradScaler` 解决：先放大 loss、反传、再缩回梯度。这带来两个约束：

1. **loss 必须能安全放大**：若 loss 本身已溢出成 `inf`，scaler 会不断减半直到放弃。看到 `GradScaler` 反复降低 scale，先查 loss 有没有 `inf`
2. **梯度裁剪要在 `scaler.unscale_` 之后做**：

```python
scaler.scale(loss).backward()
scaler.unscale_(optimizer)                       # 先还原真实梯度
torch.nn.utils.clip_grad_norm_(model.parameters(), 1.0)
scaler.step(optimizer)
scaler.update()
```

顺序错的话，裁剪的是被放大 $2^{16}$ 倍的梯度，等于没裁。

## 四、梯度累积

小显存跑大 batch 时累积梯度：

```python
loss = criterion(out, target) / accum_steps     # 注意要除
loss.backward()
if (step + 1) % accum_steps == 0:
    optimizer.step()
    optimizer.zero_grad()
```

两个细节：

- **要除以累积步数**，否则等效学习率被放大 `accum_steps` 倍
- **BatchNorm 的行为不等价**：BN 的统计量是按 micro-batch 算的，累积 8 次 ≠ 真 batch 8 倍。要么换 GroupNorm/LayerNorm，要么用 `SyncBatchNorm`

## 五、权重衰减 vs L2 正则

在 SGD 里两者等价，在 **Adam 里不等价**：

- 经典 L2：把 $\frac{\lambda}{2}\lVert w\rVert^2$ 加进 loss，梯度是 $\lambda w$，会被 Adam 的二阶矩归一化掉
- **AdamW**：解耦，直接对参数做 $w\leftarrow w-\eta\lambda w$，不受自适应缩放影响

所以"加了 weight decay 但用的是 Adam 而不是 AdamW"是一个常见的隐性 bug：正则强度被自适应学习率吞掉了，实际效果远弱于预期。

另外，**bias 和归一化层的参数通常不 decay**——它们不参与特征方向的选择，衰减它们只会拖慢收敛。

## 六、loss 曲线诊断表

| 现象 | 常见原因 |
|---|---|
| loss 变 `NaN` | 学习率过大、log(0)、除零、fp16 溢出、空掩码 Dice |
| loss 震荡不下 | batch 太小、学习率过大、需要 warmup、梯度裁剪阈值过小 |
| loss 正常下降但指标不动 | loss 与指标错位、验证集泄漏、`reduction` 分母错、评估代码 bug |
| 某任务 loss 涨、另一任务降 | 梯度冲突，考虑 PCGrad 或分阶段训练 |
| 训练 loss 降、验证 loss 升 | 过拟合，或验证集分布不同（如 camera 参数、光照） |
| 多卡 loss 与单卡不一致 | 归约语义（`mean` vs `sum`）、有效样本数不同、BN 统计 |

## 七、五个高频坑

1. **`GradScaler` 与梯度裁剪顺序错**（见上）
2. **`zero_grad()` 写在 `backward()` 之前**：梯度被清掉了，模型根本不更新
3. **多个 loss 相加后忘了 `.mean()`**：`sum` 会让 loss 随 batch 内元素数线性变化，学习率等效被放大
4. **动态权重导致 loss 不可比**：加了 Uncertainty Weighting 后，loss 曲线数值含义变了，不能和之前的实验曲线对比
5. **DDP 下某张卡 loss 为 0 时跳过**：各卡 loss key 数量不一致会导致集合通信卡死。要么所有卡都算（值为 0），要么在通信前统一聚合

## 八、我的理解

多任务训练最难的不是选加权算法，而是**判断"现在不平衡"到底出在哪一层**：是 loss 量级、梯度量级，还是某个任务根本没在学（比如没有正样本）？我的排查顺序是：

1. 每个任务单独打印 loss 与梯度范数
2. 单独训每个任务，确认单任务能收敛
3. 再联合训练，用**手工权重**扫几个量级（$10^{-2}, 10^{-1}, 1, 10$）
4. 只有确认"梯度确实互相冲突"才上 PCGrad 这类方法

跳过第 2 步直接上自适应加权，往往是在给一个 bug 加一层平滑。

## Related

- [Loss 知识地图](./index.md)
- [01 回归损失](./01-regression-losses.md) — fp16 平方溢出
- [02 分类损失](./02-classification-losses.md) — `ignore_index` 与分母
- [03 检测与分割损失](./03-detection-and-segmentation-losses.md) — 分类/定位权重失衡
- [04 生成与表示学习损失](./04-generative-and-contrastive-losses.md) — 重建项与 KL 项的平衡
- [Training Optimization](./../foundations/training-optimization/) — 优化器、更新几何与训练动力学
- [Muon 优化器](./../foundations/training-optimization/muon-optimizer.md) — 更新规则的几何视角
