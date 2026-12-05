---
title: 面试 Coding 02：双指针与滑动窗口
type: concept
status: growing
tags: [Interview, Two Pointers, Sliding Window, String, C++]
created: 2026-12-05
updated: 2026-12-05
---

# 面试 Coding 02：双指针与滑动窗口

## 一句话理解

双指针不是“有两个下标”这么简单，而是要找到一个事实：**当一个指针向前移动后，另一个指针不需要回退。** 其中 $n$ 表示输入元素个数。在满足条件的两元素/窗口问题中，这种单调性可把二重枚举压成 $O(n)$ 扫描；若先排序，总时间可能是 $O(n\log n)$。不是所有双指针题都为线性时间：下文三数之和仍有一层固定元素的枚举，总时间为 $O(n^2)$。

## 1. 对撞指针

适用于有序数组、从两端向中间收缩、判断回文。

### 代表：三数之和

固定第一个数 `i`，再用 `left/right` 在 `[i+1, n)` 中寻找目标。数组先排序，排序的作用不是为了答案有序，而是让和随指针移动具有方向性。

```cpp
std::sort(nums.begin(), nums.end());
for (int i = 0; i < static_cast<int>(nums.size()); ++i) {
    if (i > 0 && nums[i] == nums[i - 1]) continue;
    int left = i + 1, right = static_cast<int>(nums.size()) - 1;
    while (left < right) {
        const long long sum = 1LL * nums[i] + nums[left] + nums[right];
        if (sum < 0) ++left;
        else if (sum > 0) --right;
        else {
            // 记录答案，然后跳过相同值，避免重复三元组。
            ++left;
            --right;
            while (left < right && nums[left] == nums[left - 1]) ++left;
            while (left < right && nums[right] == nums[right + 1]) --right;
        }
    }
}
```

**不变量**：在固定 `i` 后，`left` 左侧和 `right` 右侧的组合已经不可能产生未检查的答案；每次移动都排除一批组合。

### 代表：盛最多水的容器

左右指针代表一个候选区间。面积由较短边决定，所以移动较高的一侧不能增加有效上限；必须移动较短的一侧。

## 2. 同向双指针

适用于“快慢指针”“原地删除”“合并两个有序序列”。

- `read/write`：保留满足条件的元素，写指针不超过读指针。
- `slow/fast`：链表找中点、去重、检测环。
- 两个数组指针：比较当前最小/最大候选，决定谁前进。

典型题：Remove Duplicates from Sorted Array、Move Zeroes、Merge Sorted Array、Linked List Cycle。

## 3. 滑动窗口

窗口通常是 `[left, right]` 或 `[left, right)`，必须明确边界口径。右指针扩张，维护窗口状态；状态违反约束时移动左指针，直到恢复合法。

```cpp
std::unordered_map<char, int> count;
int left = 0, answer = 0;
for (int right = 0; right < static_cast<int>(s.size()); ++right) {
    ++count[s[right]];
    while (count[s[right]] > 1) {
        --count[s[left++]];
    }
    answer = std::max(answer, right - left + 1);
}
```

这里 `s` 是输入字符串，`answer` 是最长无重复窗口长度。该片段按 `std::string` 的字节处理字符，适合 ASCII 等题目约束；UTF-8 字节不等于 Unicode 字符，不能直接把这段逻辑当作中文字符计数。长度与下标假定能用 `int` 表示。

### 三类窗口题

| 问法 | 维护什么 | 典型题 |
|---|---|---|
| 最长合法窗口 | 违反条件就收缩 | 无重复最长子串、至多 K 个不同字符 |
| 最短满足窗口 | 满足条件后尽量收缩 | 最小覆盖子串、长度最小子数组 |
| 固定长度窗口 | 进一个、出一个 | 最大平均值、排列匹配 |

**识别信号**：连续子串/子数组、最长/最短、窗口内计数或总和约束。

## 最小覆盖子串的状态

维护 `need` 表示目标字符还需要多少，`missing` 表示尚未满足的字符总量。右指针加入字符时更新状态；当 `missing == 0`，左指针尽量收缩并更新答案。

最容易错的是“窗口内出现次数”和“还缺多少个”混在一起。先写出状态含义，再决定加减方向。

## 什么时候不能用滑窗

- 数组包含负数，窗口和不再单调。
- 条件需要回看任意历史而不是连续窗口状态。
- 右指针扩张后，左指针可能需要回退。

这些情况可考虑前缀和 + 哈希、单调队列、排序或 DP。

## 复杂度与边界

每个指针最多从左到右走一次，因此典型窗口为 $O(n)$；$n$ 表示字符串或数组长度。测试空输入、全重复、无答案、答案在首尾、目标字符重复、整数和溢出。

## Related

- [数组、哈希与前缀和](./01-array-hash-prefix-sum.md)
- [链表、栈与队列](./03-linked-list-stack-queue.md)
- [面试解题流程与复盘](./09-interview-method-and-checklist.md)
