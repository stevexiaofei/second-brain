---
title: 面试 Coding 01：数组、哈希与前缀和
type: concept
status: growing
tags: [Interview, Array, Hash Table, Prefix Sum, C++]
created: 2026-12-05
updated: 2026-12-05
---

# 面试 Coding 01：数组、哈希与前缀和

## 核心直觉

数组题的第一问不是“用哪种排序”，而是：**我能不能用一个额外状态，把过去的信息压缩成下一步需要的答案？**

最常见的三种压缩：

1. 哈希表记录“值 → 位置/次数/状态”。
2. 前缀和记录“从起点到当前位置的累计量”。
3. 原地交换或覆盖，利用数组位置保存状态。

## 高频模式

### 1. 补数查找：Two Sum

遍历到当前值 $x$ 时，目标和为 $T$，所需补数为 $T-x$。其中 $x$ 表示当前元素，$T$ 表示目标和；哈希表保存之前出现的值及其位置。

```cpp
std::unordered_map<long long, int> seen;
for (int i = 0; i < static_cast<int>(nums.size()); ++i) {
    const long long need = 1LL * target - nums[i];
    if (auto it = seen.find(need); it != seen.end()) {
        return {it->second, i};
    }
    seen[nums[i]] = i;
}
return {};
```

**不变量**：处理下标 `i` 时，`seen` 只包含 `[0, i)` 的元素。

**易错点**：先插入当前值会让同一个元素被使用两次；重复值要保留能产生合法答案的位置。

### 2. 计数与频次

适用于“是否重复”“出现次数”“按频次分组”等问题。先判断题目是否只需要集合：只需要存在性时用 `unordered_set`，需要次数时用 `unordered_map`。

典型题：Contains Duplicate、Valid Anagram、Group Anagrams、Top K Frequent Elements。

**复杂度口径**：哈希平均查找为 $O(1)$，但最坏情况与哈希实现有关；$n$ 表示元素个数时，常见总复杂度写作平均 $O(n)$，额外空间为 $O(n)$。

### 3. 前缀和：把区间和变成两次查表

对数组 $a$ 定义前缀和 $P$：$P_0=0$，并且 $P_i$ 表示前 $i$ 个元素的和，$P_i= a_0+a_1+\cdots+a_{i-1}$。下标从 0 开始。

令 $n$ 为数组长度，$l$、$r$ 为满足 $0\leq l\leq r\leq n$ 的区间端点，则区间 $[l,r)$ 的和为 $P_r-P_l$。$K$ 表示目标和；遍历当前前缀和 $P_i$ 时，查找之前是否出现过 $P_i-K$。

下面片段求的是**和为 K 的最长连续子数组长度**，不是子数组个数。`nums` 为输入，`k` 为目标和，`answer` 为最长长度；假设输入长度能用 `int` 表示，前缀和及其与目标的差能用 `long long` 表示。

```cpp
std::unordered_map<long long, int> first{{0, 0}};
long long prefix = 0;
int answer = 0;
for (int i = 0; i < static_cast<int>(nums.size()); ++i) {
    prefix += nums[i];
    if (auto it = first.find(prefix - k); it != first.end()) {
        answer = std::max(answer, i + 1 - it->second);
    }
    first.emplace(prefix, i + 1); // 保留最早位置，长度才最大
}
```

若题目改为 **Subarray Sum Equals K（统计个数）**，哈希表应保存每个前缀和的出现次数，而不是最早位置：初始 `count[0] = 1`，每步先把 `count[prefix - k]` 加入答案，再增加 `count[prefix]`。例如 `[1, -1, 1]` 的目标为 1 时，共有 3 个符合的子数组，最长长度是 3；两个问题虽然答案恰好相同，但状态含义不同。计数答案可能超过 `int`，应根据规模选择类型。

**识别信号**：连续子数组、区间和、和为 K、元素可能为负数。元素有负数时，普通滑动窗口的单调性通常失效，优先考虑前缀和 + 哈希。

### 4. 原地数组状态

典型题：Move Zeroes、Rotate Array、Product of Array Except Self、First Missing Positive。

先问：是否允许修改输入？是否要求额外空间 $O(1)$？如果允许覆盖，双指针或“值映射到下标”常能把空间降下来，但要额外证明覆盖顺序不会丢失仍需使用的数据。

## 常见误区

- 把“连续”误写成任意子集；前缀和和滑窗都依赖连续性。
- 对含负数的数组强行使用“窗口和超过目标就左移”的规则。
- `unordered_map::operator[]` 在只读查询时意外插入默认值；查询用 `find` 更清楚。
- 前缀和使用 `int` 导致溢出；累计值可能超过单个元素类型。
- 只记得平均复杂度，不说明哈希表的额外空间和最坏情况口径。

## 练习顺序

1. Two Sum → Contains Duplicate → Valid Anagram。
2. Group Anagrams → Longest Consecutive Sequence。
3. Subarray Sum Equals K → Continuous Subarray Sum。
4. Product of Array Except Self → First Missing Positive。

## 面试复述模板

> 我需要保存的是“过去对未来仍有用的信息”。如果只需要存在性就用集合；如果要位置或次数就用映射；如果问题问连续区间，就考虑前缀状态。循环不变量是：处理当前位置前，辅助结构已经准确描述所有历史元素，且不会包含当前元素的未来信息。

## Related

- [双指针与滑动窗口](./02-two-pointers-sliding-window.md)
- [区间、位运算与数学技巧](./07-interval-bit-math.md)
- [Fenwick Tree 与动态加权采样](../fenwick-tree-weighted-sampling.md)
