"""Tiny 2-layer grid A* router used by gen_board.py (no external autorouter needed).

Grid-based (default 0.254 mm, aligned to the 2.54 mm header pins), 8 directions, turn penalties,
F.Cu preferred, vias allowed. Clearance is enforced geometrically: a cell is blocked for a net
when its distance to any copper of another net is below half-width + clearance + margin.
"""
import heapq
import math

import numpy as np

CLEAR = 0.2          # copper clearance (mm)
MARGIN = 0.035       # grid discretisation margin
VIA_R = 0.3          # via pad radius
B_COST = 3.0         # B.Cu is the GND plane: discourage routing there
VIA_COST = 30.0
TURN_COST = 0.7      # per 45 degrees
MAX_EXPAND = 1_200_000  # desiste da ligação depois de tantos estados (falha rápida; gen_board tenta de novo)
DIRS = [(1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1), (0, -1), (1, -1)]


class Router:
    def __init__(self, w, h, g, gx0, gy0, edge_clear=0.5, corner_r=3.0):
        self.W, self.H, self.g = w, h, g
        self.nx = int((w - gx0) / g) + 1
        self.ny = int((h - gy0) / g) + 1
        self.xs = gx0 + np.arange(self.nx) * g
        self.ys = gy0 + np.arange(self.ny) * g
        self.edge_clear = edge_clear
        self.corner_r = corner_r
        self.obs = []      # (kind, params, net, layers)
        self.novia = []    # retângulos onde não pode via (textos da serigrafia)
        self.nvias = 0
        self.length = 0.0

    # ---------------------------------------------------------------- obstacles
    def add_pad(self, x, y, hx, hy, r, net):
        self.obs.append(("rr", (x, y, hx, hy, r), net, (0, 1)))

    def add_circle(self, x, y, r, net, both=True):
        self.obs.append(("rr", (x, y, r, r, r), net, (0, 1) if both else (0,)))

    def add_rect(self, x1, y1, x2, y2, net):
        self.obs.append(("rr", ((x1 + x2) / 2, (y1 + y2) / 2, (x2 - x1) / 2, (y2 - y1) / 2, 0.0), net, (0, 1)))

    def add_novia_rect(self, x1, y1, x2, y2):
        self.novia.append((x1, y1, x2, y2))

    def add_seg(self, layer, x1, y1, x2, y2, hw, net):
        self.obs.append(("seg", (x1, y1, x2, y2, hw), net, (layer,)))

    def _bbox(self, kind, p):
        if kind == "rr":
            x, y, hx, hy, _ = p
            return x - hx, y - hy, x + hx, y + hy
        x1, y1, x2, y2, hw = p
        return min(x1, x2) - hw, min(y1, y2) - hw, max(x1, x2) + hw, max(y1, y2) + hw

    def _dist(self, kind, p, X, Y):
        if kind == "rr":
            x, y, hx, hy, r = p
            dx = np.maximum(np.abs(X - x) - (hx - r), 0)
            dy = np.maximum(np.abs(Y - y) - (hy - r), 0)
            return np.hypot(dx, dy) - r
        x1, y1, x2, y2, hw = p
        vx, vy = x2 - x1, y2 - y1
        L2 = vx * vx + vy * vy
        t = np.zeros_like(X) if L2 == 0 else np.clip(((X - x1) * vx + (Y - y1) * vy) / L2, 0, 1)
        return np.hypot(X - (x1 + t * vx), Y - (y1 + t * vy)) - hw

    def _blocked(self, net, need, layer):
        b = np.zeros((self.ny, self.nx), dtype=bool)
        X, Y = np.meshgrid(self.xs, self.ys)
        e = self.edge_clear + need - CLEAR
        b |= (X < e) | (X > self.W - e) | (Y < e) | (Y > self.H - e)
        r = self.corner_r
        for cx, cy in ((r, r), (self.W - r, r), (r, self.H - r), (self.W - r, self.H - r)):
            inq = (np.abs(X - cx) <= r + 0.01) & (np.abs(Y - cy) <= r + 0.01) & \
                  (np.sign(X - cx) == np.sign(cx - self.W / 2)) & (np.sign(Y - cy) == np.sign(cy - self.H / 2))
            b |= inq & (np.hypot(X - cx, Y - cy) > r - e)
        for kind, p, onet, layers in self.obs:
            if layer not in layers or (onet is not None and onet == net):
                continue
            x1, y1, x2, y2 = self._bbox(kind, p)
            i1 = max(int((x1 - need - self.xs[0]) / self.g) - 1, 0)
            i2 = min(int((x2 + need - self.xs[0]) / self.g) + 2, self.nx)
            j1 = max(int((y1 - need - self.ys[0]) / self.g) - 1, 0)
            j2 = min(int((y2 + need - self.ys[0]) / self.g) + 2, self.ny)
            if i1 >= i2 or j1 >= j2:
                continue
            d = self._dist(kind, p, X[j1:j2, i1:i2], Y[j1:j2, i1:i2])
            b[j1:j2, i1:i2] |= d < need
        return b

    def via_ok(self, net, x, y, extra=0.0):
        need = VIA_R + CLEAR + MARGIN + extra
        for layer in (0, 1):
            for kind, p, onet, layers in self.obs:
                if layer not in layers or (onet is not None and onet == net):
                    continue
                if self._dist(kind, p, np.array([x]), np.array([y]))[0] < need:
                    return False
        for (x1, y1, x2, y2) in self.novia:
            if x1 - VIA_R < x < x2 + VIA_R and y1 - VIA_R < y < y2 + VIA_R:
                return False
        e = self.edge_clear + VIA_R
        return e < x < self.W - e and e < y < self.H - e

    def seg_ok(self, net, layer, x1, y1, x2, y2, hw):
        """Segmento livre (folga + meia largura) de cobre de outras redes nesta camada?"""
        n = max(int(math.hypot(x2 - x1, y2 - y1) / 0.05), 1)
        X = np.linspace(x1, x2, n + 1)
        Y = np.linspace(y1, y2, n + 1)
        need = hw + CLEAR + MARGIN
        for kind, p, onet, layers in self.obs:
            if layer not in layers or (onet is not None and onet == net):
                continue
            if (self._dist(kind, p, X, Y) < need).any():
                return False
        return True

    def idx(self, x, y):
        return (int(round((x - self.xs[0]) / self.g)), int(round((y - self.ys[0]) / self.g)))

    # ---------------------------------------------------------------- A*
    def route(self, net, a, b, width, b_top=False):
        """Liga a até b. A partida é sempre na face de cima; b_top exige chegar em cima (pad SMD)."""
        hw = width / 2
        need = hw + CLEAR + MARGIN
        blk = [self._blocked(net, need, 0), self._blocked(net, need, 1)]
        vneed = VIA_R + CLEAR + MARGIN
        vb = self._blocked(net, vneed, 0) | self._blocked(net, vneed, 1)
        if self.novia:
            X, Y = np.meshgrid(self.xs, self.ys)
            for (x1, y1, x2, y2) in self.novia:
                vb |= (X > x1 - VIA_R) & (X < x2 + VIA_R) & (Y > y1 - VIA_R) & (Y < y2 + VIA_R)
        nx, ny = self.nx, self.ny
        (si, sj), (ti, tj) = self.idx(*a), self.idx(*b)
        for L in (0, 1):
            blk[L][sj, si] = False
            blk[L][tj, ti] = False
        free = [(~blk[0]).ravel().tolist(), (~blk[1]).ravel().tolist()]
        vfree = (~vb).ravel().tolist()

        def h(i, j):
            dx, dy = abs(i - ti), abs(j - tj)
            return (max(dx, dy) - min(dx, dy)) + 1.41421356 * min(dx, dy)

        # state = ((L * ny + j) * nx + i) * 9 + d
        def enc(L, i, j, d):
            return ((L * ny + j) * nx + i) * 9 + d

        start = enc(0, si, sj, 8)
        gbest = {start: 0.0}
        prev = {start: None}
        openq = [(h(si, sj), 0.0, start)]
        closed = set()
        goal = None
        while openq:
            f, gc, s = heapq.heappop(openq)
            if s in closed:
                continue
            closed.add(s)
            if len(closed) > MAX_EXPAND:
                break
            d = s % 9
            cell = s // 9
            i = cell % nx
            j = (cell // nx) % ny
            L = cell // (nx * ny)
            if i == ti and j == tj and (L == 0 or not b_top):
                goal = s
                break
            for nd, (di, dj) in enumerate(DIRS):
                if d != 8:
                    k = abs(nd - d)
                    k = min(k, 8 - k)
                    if k > 2:
                        continue
                    tc = TURN_COST * k
                else:
                    tc = 0.0
                ni, nj = i + di, j + dj
                if not (0 <= ni < nx and 0 <= nj < ny):
                    continue
                if not free[L][nj * nx + ni]:
                    continue
                step = (1.41421356 if di and dj else 1.0) * (1.0 if L == 0 else B_COST)
                ng = gc + step + tc
                ns = enc(L, ni, nj, nd)
                if ng < gbest.get(ns, 1e18):
                    gbest[ns] = ng
                    prev[ns] = s
                    heapq.heappush(openq, (ng + h(ni, nj), ng, ns))
            # layer change (via) - only from a straight run start, not at the pads themselves
            if vfree[j * nx + i] and not (i == si and j == sj):
                OL = 1 - L
                if free[OL][j * nx + i]:
                    ng = gc + VIA_COST
                    ns = enc(OL, i, j, 8)
                    if ng < gbest.get(ns, 1e18):
                        gbest[ns] = ng
                        prev[ns] = s
                        heapq.heappush(openq, (ng + h(i, j), ng, ns))
        if goal is None:
            return None
        path = []
        s = goal
        while s is not None:
            cell = s // 9
            path.append((cell // (nx * ny), cell % nx, (cell // nx) % ny))
            s = prev[s]
        path.reverse()
        return self._commit(net, path, a, b, hw)

    def _commit(self, net, path, a, b, hw):
        pts = [(L, float(self.xs[i]), float(self.ys[j])) for (L, i, j) in path]
        segs = []
        # split into same-layer runs, vias between
        runs, cur = [], [pts[0]]
        for p in pts[1:]:
            if p[0] != cur[-1][0]:
                runs.append(cur)
                segs.append(("via", p[1], p[2]))
                cur = [p]
            else:
                cur.append(p)
        runs.append(cur)
        # pad-centre stubs
        runs[0].insert(0, (runs[0][0][0], a[0], a[1]))
        runs[-1].append((runs[-1][-1][0], b[0], b[1]))
        out = []
        for run in runs:
            L = run[0][0]
            q = [(x, y) for (_, x, y) in run]
            # drop duplicates, then merge collinear points
            q2 = [q[0]]
            for p in q[1:]:
                if math.hypot(p[0] - q2[-1][0], p[1] - q2[-1][1]) > 1e-6:
                    q2.append(p)
            m = [q2[0]]
            for k in range(1, len(q2) - 1):
                ax, ay = q2[k][0] - m[-1][0], q2[k][1] - m[-1][1]
                bx, by = q2[k + 1][0] - q2[k][0], q2[k + 1][1] - q2[k][1]
                if abs(ax * by - ay * bx) > 1e-9:
                    m.append(q2[k])
            if len(q2) > 1:
                m.append(q2[-1])
            for k in range(len(m) - 1):
                out.append(("seg", L, m[k][0], m[k][1], m[k + 1][0], m[k + 1][1]))
                self.add_seg(L, m[k][0], m[k][1], m[k + 1][0], m[k + 1][1], hw, net)
                self.length += math.hypot(m[k + 1][0] - m[k][0], m[k + 1][1] - m[k][1])
        for s in segs:
            self.add_circle(s[1], s[2], VIA_R, net, both=True)
            self.nvias += 1
        return out + segs

    def stats(self):
        return dict(vias=self.nvias, length_mm=round(self.length, 1))
