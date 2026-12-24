"""mini_lance.py —— 用最少的代码把 Lance 的四个机制跑通，便于看清内部细节。

对应真实 Lance 的存储布局（这里是简化版）：

    mydb/
      _latest                     # 当前版本号（真实是 _latest.manifest）
      versions/1.json             # manifest：这一版由哪些 fragment 组成
      data/f0/id.bin   id.idx     # 一列一个数据文件 + 一个 offset 索引
      data/f0/tag.bin  tag.idx    # 第 i 行的字节区间 = (idx[i], idx[i+1])
      data/f0/vec.bin  vec.idx    # 想读哪一行，直接 seek，不用扫整列
      versions/2.json             # append 只新增 fragment，旧文件一个都不改

四个机制在代码里的位置：
  1. 列存        _write_column / _read_cells  —— 每列独立文件
  2. 随机访问    _read_cells 里的 seek         —— 只读目标行的字节区间
  3. 版本        manifest + versions/N.json    —— append 只加 fragment，旧版本仍可读
  4. 向量索引    _build_ivf / vector_search    —— 索引与 manifest 同版本，删除只写墓碑
"""

import json
import os
import shutil
import struct

DIM = 4
SCHEMA = {"id": "int64", "tag": "utf8", "vec": f"list<f64>[{DIM}]"}


# --------------------------------------------------------------------------
# 编码：每列一种字节布局（真实 Lance 用 Flat/List/Struct 等 encoder）
# --------------------------------------------------------------------------
def _pack(col, v):
    if col == "id":
        return struct.pack("<q", v)
    if col == "vec":
        return struct.pack(f"<{DIM}d", *v)
    if col == "tag":
        return v.encode()
    raise KeyError(col)


def _unpack(col, buf):
    if col == "id":
        return struct.unpack("<q", buf)[0]
    if col == "vec":
        return struct.unpack(f"<{DIM}d", buf)
    if col == "tag":
        return buf.decode()
    raise KeyError(col)


def _dist2(a, b):
    return sum((x - y) ** 2 for x, y in zip(a, b))


# --------------------------------------------------------------------------
# 列存写入：data 文件 + offset 索引（idx 有 n+1 项，最后一项 = 总长度）
# --------------------------------------------------------------------------
def _write_column(frag_path, col, values):
    data, offsets = bytearray(), [0]
    for v in values:
        data += _pack(col, v)
        offsets.append(len(data))
    with open(os.path.join(frag_path, col + ".bin"), "wb") as f:
        f.write(data)
    with open(os.path.join(frag_path, col + ".idx"), "wb") as f:
        f.write(struct.pack(f"<{len(offsets)}q", *offsets))


# --------------------------------------------------------------------------
# 列存读取：先读 offset 索引，再只 seek 目标行
# stats 记录真实读了多少字节，用来验证"列裁剪"和"随机访问"确实少读了
# --------------------------------------------------------------------------
def _read_cells(frag_path, col, local_idxs, stats):
    with open(os.path.join(frag_path, col + ".idx"), "rb") as f:
        raw = f.read()  # 真实实现按页预读；这里整份读，方便统计
    stats["index"] += len(raw)
    offsets = struct.unpack(f"<{len(raw) // 8}q", raw)
    out = {}
    with open(os.path.join(frag_path, col + ".bin"), "rb") as f:
        for i in local_idxs:
            start, end = offsets[i], offsets[i + 1]
            f.seek(start)
            buf = f.read(end - start)
            stats["data"] += len(buf)
            out[i] = _unpack(col, buf)
    return out


# --------------------------------------------------------------------------
# 极简 IVF 向量索引：k-means 分桶 + 查询只扫最近的 nprobe 个桶
# 真实 Lance 默认是 IVF_PQ（带乘积量化压缩），也支持 HNSW
# --------------------------------------------------------------------------
def _build_ivf(vectors, nlist=2, iters=6):
    cents = [list(v) for v in vectors[:nlist]]
    for _ in range(iters):
        buckets = [[] for _ in cents]
        for rid, v in enumerate(vectors):
            buckets[min(range(len(cents)), key=lambda j: _dist2(v, cents[j]))].append(rid)
        for j, b in enumerate(buckets):
            if b:
                cents[j] = [sum(vectors[i][d] for i in b) / len(b) for d in range(DIM)]
    return {"kind": "ivf", "nlist": nlist, "centroids": cents, "buckets": buckets}


class MiniLance:
    def __init__(self, path, manifest):
        self.path, self.m = path, manifest
        self._build_rowmap()

    def _build_rowmap(self):
        self.rowmap = []  # 全局 rowid -> (fragment 目录, 局部行号)
        for fr in self.m["fragments"]:
            self.rowmap += [(fr["dir"], i) for i in range(fr["num_rows"])]

    # ---------------- 打开 / 版本 ----------------
    @classmethod
    def create(cls, path):
        shutil.rmtree(path, ignore_errors=True)
        os.makedirs(os.path.join(path, "versions"), exist_ok=True)
        m = {"version": 0, "schema": SCHEMA, "fragments": [], "deleted": [], "index": None}
        cls._commit(path, m)
        return cls(path, m)

    @classmethod
    def open(cls, path, version=None):
        if version is None:
            with open(os.path.join(path, "_latest")) as f:
                version = int(f.read())
        with open(os.path.join(path, "versions", f"{version}.json")) as f:
            return cls(path, json.load(f))

    @staticmethod
    def _commit(path, m):
        with open(os.path.join(path, "versions", f"{m['version']}.json"), "w") as f:
            json.dump(m, f, ensure_ascii=False)
        with open(os.path.join(path, "_latest"), "w") as f:
            f.write(str(m["version"]))

    def versions(self):
        return sorted(int(n[:-5]) for n in os.listdir(os.path.join(self.path, "versions")))

    # ---------------- 写入：只新增 fragment，旧文件不动 ----------------
    def append(self, rows):
        fid = len(self.m["fragments"])
        frag_dir = f"data/f{fid}"
        os.makedirs(os.path.join(self.path, frag_dir), exist_ok=True)
        for col in self.m["schema"]:  # 列存：每列一个文件
            _write_column(os.path.join(self.path, frag_dir), col, [r[col] for r in rows])
        m = {
            **self.m,
            "version": self.m["version"] + 1,
            "fragments": self.m["fragments"] + [{"id": fid, "dir": frag_dir, "num_rows": len(rows)}],
        }
        m["index"] = self._rebuild_index(m)  # 索引随版本落盘（简化：全量重建）
        self._commit(self.path, m)
        self.m = m
        self._build_rowmap()
        return m["version"]

    def _rebuild_index(self, m):
        vecs = MiniLance(self.path, m).to_pylist(columns=["vec"], include_deleted=True)
        return _build_ivf([v["vec"] for v in vecs])

    # ---------------- 删除：只写墓碑，不重写数据 ----------------
    def delete(self, ids):
        rows = self.to_pylist(columns=["id"], include_deleted=True)
        gone = [i for i, r in enumerate(rows) if r["id"] in set(ids)]
        m = {**self.m, "version": self.m["version"] + 1,
             "deleted": sorted(set(self.m["deleted"]) | set(gone))}
        self._commit(self.path, m)
        self.m = m
        self._build_rowmap()
        return m["version"]

    # ---------------- 读 ----------------
    def to_pylist(self, columns=None, rowids=None, stats=None, include_deleted=False):
        stats = {} if stats is None else stats
        stats.setdefault("index", 0)
        stats.setdefault("data", 0)
        columns = columns or list(self.m["schema"])
        rowids = list(range(len(self.rowmap))) if rowids is None else list(rowids)
        if not include_deleted:
            dead = set(self.m["deleted"])
            rowids = [r for r in rowids if r not in dead]
        rows = [{} for _ in rowids]
        by_frag = {}  # 同一 fragment 的同一列只打开一次
        for pos, rid in enumerate(rowids):
            frag_dir, local = self.rowmap[rid]
            by_frag.setdefault(frag_dir, []).append((pos, local))
        for frag_dir, items in by_frag.items():
            for col in columns:
                vals = _read_cells(os.path.join(self.path, frag_dir), col,
                                   [l for _, l in items], stats)
                for pos, local in items:
                    rows[pos][col] = vals[local]
        return rows

    def get_row(self, rid, stats=None):
        return self.to_pylist(rowids=[rid], stats=stats)[0]

    def vector_search(self, q, k=3, nprobe=1, stats=None):
        """返回 (topk, 实际扫描行数)。扫描行数是判断索引有没有生效的关键。"""
        stats = {"index": 0, "data": 0} if stats is None else stats
        dead = set(self.m["deleted"])
        idx = self.m["index"]
        if idx:
            order = sorted(range(len(idx["centroids"])),
                           key=lambda j: _dist2(q, idx["centroids"][j]))[:nprobe]
            cand = sorted({r for j in order for r in idx["buckets"][j]} - dead)
        else:
            cand = [r for r in range(len(self.rowmap)) if r not in dead]
        vecs = self.to_pylist(columns=["vec", "tag"], rowids=cand, stats=stats)
        top = sorted((_dist2(q, v["vec"]), rid, v["tag"]) for rid, v in zip(cand, vecs))[:k]
        return top, len(cand)


# --------------------------------------------------------------------------
# 演示：把四个机制各跑一遍
# --------------------------------------------------------------------------
if __name__ == "__main__":
    db = MiniLance.create("./_mini_lance")

    batch1 = [
        {"id": 1, "tag": "雨天-城市", "vec": [0.95, 0.05, 0.00, 0.00]},
        {"id": 2, "tag": "雨天-高速", "vec": [0.90, 0.10, 0.00, 0.00]},
        {"id": 3, "tag": "夜间-城市", "vec": [1.00, 0.00, 0.05, 0.00]},
        {"id": 4, "tag": "夜间-高速", "vec": [0.92, 0.08, 0.02, 0.00]},
        {"id": 5, "tag": "晴天-城市", "vec": [0.05, 0.95, 0.00, 0.00]},
    ]
    batch2 = [
        {"id": 6, "tag": "晴天-高速", "vec": [0.08, 0.92, 0.02, 0.00]},
        {"id": 7, "tag": "施工区", "vec": [0.10, 0.85, 0.05, 0.00]},
        {"id": 8, "tag": "隧道", "vec": [0.98, 0.02, 0.10, 0.00]},
        {"id": 9, "tag": "学校区域", "vec": [0.02, 0.98, 0.00, 0.00]},
    ]

    v1 = db.append(batch1)
    v2 = db.append(batch2)
    print(f"[版本] 写入两批 -> v{v1}, v{v2}；当前历史 {db.versions()}")
    print(f"[版本] v2 的 fragment 数 = {len(db.m['fragments'])}（v1 只有 1 个，旧文件没被重写）\n")

    # 1) 列裁剪：只读 tag 列 vs 读全部列
    s1, s2 = {}, {}
    db.to_pylist(columns=["tag"], stats=s1)
    db.to_pylist(stats=s2)
    print("[列裁剪] 只读 tag 列 :", s1, "总字节", sum(s1.values()))
    print("[列裁剪] 读全部三列 :", s2, "总字节", sum(s2.values()), "\n")

    # 2) 随机访问：只取第 7 行
    s3 = {}
    print("[随机读] rowid=7 =", db.get_row(7, stats=s3), "| 本次读取", s3, "\n")

    # 3) 向量索引：nprobe=1 时只扫部分桶
    q = [0.99, 0.01, 0.00, 0.00]
    stats = {}
    top_idx, scanned_idx = db.vector_search(q, k=3, nprobe=1, stats=stats)
    candidate_all = db.to_pylist(columns=["vec", "tag"])
    all_dist = sorted(
        (_dist2(q, r["vec"]), i, r["tag"]) for i, r in enumerate(candidate_all)
    )[:3]
    print(f"[向量检索] 带 IVF(nprobe=1) 扫描 {scanned_idx}/9 行 -> {[t for _, _, t in top_idx]}")
    print(f"[向量检索] 暴力扫描 9/9 行          -> {[t for _, _, t in all_dist]}\n")

    # 4) 版本与删除：删除只写墓碑
    v3 = db.delete({3, 5})
    print(f"[删除] 写入墓碑 -> v{v3}，deleted={db.m['deleted']}")
    print("[删除] 最新版本可见 id：", [r["id"] for r in db.to_pylist(columns=["id"])])
    old = MiniLance.open("./_mini_lance", version=v2)
    print("[删除] 回看 v2 仍可见 id：", [r["id"] for r in old.to_pylist(columns=["id"])], "\n")

    # 5) 磁盘布局
    print("[磁盘] 目录结构：")
    for root, _, files in os.walk("./_mini_lance"):
        depth = root.count(os.sep)
        print("  " * depth + os.path.basename(root) + "/")
        for name in sorted(files):
            print("  " * (depth + 1) + name)
