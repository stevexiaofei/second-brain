---
title: 面试 Coding 07：区间、位运算与数学技巧
type: concept
status: growing
tags: [Interview, Interval, Bit Manipulation, Math, Prefix Sum, C++]
created: 2026-12-05
updated: 2026-12-05
---

# 面试 Coding 07：区间、位运算与数学技巧

## 1. 区间：先统一端点定义

先确认区间是闭区间 `[l,r]` 还是半开区间 `[l,r)`；会议时间、数组切片、差分数组经常因为端点口径错一位。

### 合并区间

按左端点排序。扫描时维护当前合并区间 `[start,end]`：若下一区间的左端点不超过 `end`，就扩展右端点；否则提交当前区间并开始新组。

代表题：Merge Intervals、Insert Interval、Non-overlapping Intervals、Meeting Rooms。

### 差分与扫描线

如果问题是“很多区间加减，最后问每个位置覆盖几次”，可以在起点加、终点之后减，再做前缀和。若端点是连续整数，差分数组通常比逐区间更新更快。

## 2. 位运算：先写清整数语义

以下按 C++ 表达式讨论，`x`、`a` 是无符号整数（例如 `std::uint32_t`），不是任意精度数学整数；无符号运算按类型位宽取模：

- `x & 1u` 取得最低位。
- `x & (x - 1u)` 清除最低位的一个 1；输入为 0 时结果仍为 0。
- `x & (0u - x)` 取最低位的 1；使用无符号类型，避免对最小有符号值取负导致溢出。
- `(a ^ a) == 0u`、`(a ^ 0u) == a`。括号不可省略成 `a ^ a == 0`：C++ 的相等比较优先级高于按位异或，会被错误解析。

代表题：Single Number、Counting Bits、Missing Number、Reverse Bits、Power of Two。

负数右移是否算术右移、移位量是否小于类型宽度、带符号溢出是否发生，必须遵守 C++ 规则，不要只凭某台机器的表现。

## 3. 数学技巧

- 最大公约数：C++17 使用 `std::gcd(a, b)`（`<numeric>`）。对非负整数 $a$ 与正整数 $b$，欧几里得算法利用 $\gcd(a,b)=\gcd(b,a\bmod b)$；当 $b=0$ 时返回 $a$。
- 快速幂：指数按二进制拆分，时间 $O(\log n)$，其中 $n$ 是指数。
- 质数筛：同一上界下批量判断质数时，用埃氏筛。
- 计数与组合：先估算结果范围，必要时用 `long long` 或模运算。
- 随机化：先澄清是否要求严格均匀、可复现和线程安全。

## 常见错误

- 区间相邻是否算重叠没有问清楚。
- 合并区间排序后仍按原顺序处理。
- 移位量达到或超过左操作数提升后的类型位宽会触发未定义行为；例如 32 位 `unsigned` 上的 `1u << 32` 不合法。需要 64 位掩码时使用 `std::uint64_t{1} << bit`，并先保证 `bit` 在 0 到 63 之间。
- 用异或解决并非“恰好一个元素出现一次”的问题。
- 看到数学公式就跳过边界测试：0、负数、重复值、极值仍需验证。

## Related

- [数组、哈希与前缀和](./01-array-hash-prefix-sum.md)
- [双指针与滑动窗口](./02-two-pointers-sliding-window.md)
- [Fenwick Tree 与动态加权采样](../fenwick-tree-weighted-sampling.md)
