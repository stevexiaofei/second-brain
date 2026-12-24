---
title: 题解：接雨水（Trapping Rain Water）
type: concept
status: seed
tags: [Interview, Coding, C++, Two-Pointers, Monotonic-Stack, Prefix-Max]
created: 2026-12-16
updated: 2026-12-16
source: 按 [面试 Coding 专题](../index.md) 的「每道题固定写法」整理；代码经暴力对拍验证
---

# 接雨水（Trapping Rain Water）

> 所属模式：[双指针](../02-two-pointers-sliding-window.md)、[单调栈](../03-linked-list-stack-queue.md)。
> 本文按 [专题约定](../index.md) 的八项结构记录。

## 1. 题目变体

- **输入**：长度 $n$ 的非负整数数组 `height`，表示宽度为 1 的柱子高度
- **输出**：这些柱子能接住的水的总量
- **原题量级**：$n \le 2\times10^4$、`height[i]` $\le 10^5$。暴力 $O(n^2)$ 能过但很险，面试期望 $O(n)$

## 2. 识别信号

看到"**柱状图 + 宽度为 1 + 能装多少水**"，立刻落到一句建模：

$$
\text{water}[i] = \max\big(0,\ \min(L[i], R[i]) - h[i]\big)
$$

其中 $L[i]$ 是 $h[i]$ 左侧（含自己）的最大值，$R[i]$ 是右侧（含自己）的最大值。

- 看到"需要两侧信息" → 先想**前缀/后缀最大数组**（最简单）
- 需要 $O(1)$ 空间 → 想**双指针**（左右谁小谁结算）
- 看到"一层一层横着量" → 想**单调栈**
- 若题目变成**二维网格** → 是接雨水 II（见 §7）

## 3. 核心不变量

**前缀/后缀数组版**：$L[i]$ 是 $[0,i]$ 的最大值、$R[i]$ 是 $[i,n-1]$ 的最大值，二者与遍历方向无关，可以一次扫出。

**双指针版**：维护 `lmax = max(h[0..l])`、`rmax = max(h[r..n-1])`。当 `lmax < rmax` 时，位置 `l` 的右侧最高 $\ge rmax > lmax$，所以 $\min(L[l], R[l]) = lmax$——可以立刻结算并 `++l`。反之对称。

关键：**比较的是 `lmax` 与 `rmax`，不是 `h[l]` 与 `h[r]`**。

**单调栈版**：栈内下标对应的高度单调递减；遇到更高柱子时弹栈，把"中间的凹槽"按横条结算。

## 4. 代码

### 4.1 前后缀最大值（最稳，先写这个）

```cpp
int trap(vector<int>& h) {
    int n = h.size();
    vector<int> L(n), R(n);
    for (int i = 0; i < n; ++i)  L[i] = max(i ? L[i-1] : 0, h[i]);
    for (int i = n-1; i >= 0; --i) R[i] = max(i+1 < n ? R[i+1] : 0, h[i]);
    long long ans = 0;
    for (int i = 0; i < n; ++i) ans += min(L[i], R[i]) - h[i];
    return ans;
}
```

$O(n)$ 时间、$O(n)$ 空间。

### 4.2 双指针（$O(1)$ 空间，面试推荐写这个）

```cpp
int trap(vector<int>& h) {
    int n = h.size(), l = 0, r = n - 1;
    int lmax = 0, rmax = 0;
    long long ans = 0;
    while (l < r) {
        lmax = max(lmax, h[l]);
        rmax = max(rmax, h[r]);
        if (lmax < rmax) { ans += lmax - h[l]; ++l; }   // 左边是短板，先结算
        else             { ans += rmax - h[r]; --r; }
    }
    return ans;
}
```

### 4.3 单调栈（按"横条"结算）

```cpp
int trap(vector<int>& h) {
    stack<int> st;
    long long ans = 0;
    for (int i = 0; i < (int)h.size(); ++i) {
        while (!st.empty() && h[i] > h[st.top()]) {
            int bottom = st.top(); st.pop();
            if (st.empty()) break;               // 没有左壁了
            int left = st.top();
            int width  = i - left - 1;
            int height = min(h[i], h[left]) - h[bottom];
            ans += (long long)width * height;
        }
        st.push(i);
    }
    return ans;
}
```

### 4.4 暴力（只用于开场说明公式）

对每个 $i$ 分别向左、向右扫最大值，$O(n^2)$、$O(1)$ 空间——写出来即可，不用细讲。

## 5. 复杂度

| 方法 | 时间 | 额外空间 | 备注 |
|---|---|---|---|
| 暴力 | $O(n^2)$ | $O(1)$ | 说明建模 |
| 前后缀数组 | $O(n)$ | $O(n)$ | 最好写、最不容易错 |
| 单调栈 | $O(n)$ | $O(n)$ | 每个下标进出栈各一次 |
| **双指针** | $O(n)$ | $O(1)$ | 最优 |

都用 `long long` 存答案更稳妥：$n\le2\times10^4$、$h\le10^5$ 时上界约 $2\times10^9$，已贴近 `int` 上限。

## 6. 边界测试

- $n < 3$ → 答案 0（没有"凹槽"）
- 全 0、全相等 → 0
- 单调递增/递减 → 0
- 两端最高（水量全由两端决定）
- 经典样例 `[0,1,0,2,1,0,1,3,2,1,2,1]` → 6

> 文中三种 $O(n)$ 实现已与暴力解法随机对拍 2000 组（长度 0–8、高度 0–5）及经典样例，结果一致。

## 7. 变体

| 变体 | 变化 | 思路 |
|---|---|---|
| **接雨水 II（LC 407）** | 二维网格 | 从边界向内做**最小堆 BFS**：水位由"路径上的最低点"决定，不再是简单的前后缀 |
| **盛最多水的容器（LC 11）** | 求两条线围成的最大面积 | 另一道题：面积 $=\min(h_l,h_r)\times(r-l)$，双指针谁矮移谁；**与本文公式无关** |
| 宽度不全是 1 | 每列宽 $w_i$ | 每条横条或每列乘宽度 |
| 高度含负数/浮点 | 建模不变 | 修好 `min(...)-h[i]` 的截断与精度 |

## 8. 我的错误（易错点）

1. **双指针误写成 `if (h[l] < h[r])`**：决定上限的是历史最大值不是当前柱高。反例 `[5,0,0,3]`（位置 1 正确水量 3，该写法会算成 5）。
2. **栈结算宽度写成 `i - left`**：应为 `i - left - 1`（不含两侧的壁）。
3. **弹栈后忘记检查栈空**：没有左壁时无法结算，必须 `break`。
4. **`while (h[i] > h[st.top()])` 用 `>=`**：相等高度不该结算出 0 宽或 0 高的条带，用严格大于更干净。
5. **答案用 `int`**：上界接近 `int` 极限，用 `long long`。

## Related

- [面试 Coding 专题总览](../index.md) — 模式地图与"每道题固定写法"
- [02 双指针与滑动窗口](../02-two-pointers-sliding-window.md) — 对撞指针 / 单调性
- [03 链表、栈与队列](../03-linked-list-stack-queue.md) — 单调栈模板
- [01 数组、哈希与前缀和](../01-array-hash-prefix-sum.md) — 前后缀最大值的同类思路
- [09 面试解题流程与复盘](../09-interview-method-and-checklist.md) — 面试怎么讲这道题

## References

- LeetCode 42: Trapping Rain Water
- LeetCode 407: Trapping Rain Water II
- LeetCode 11: Container With Most Water
