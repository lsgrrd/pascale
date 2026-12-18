"""Small two-layer grid router for this board: A* per connection, retrying with failed nets first.

Every pad here is through-hole, so both layers are open at each pad and vias are rarely needed.
"""
import heapq
import itertools
import math

G = 0.25          # grid, mm
VIA_COST = 12.0
VIA_D = 0.8
SQ2 = math.sqrt(2)


class Router:
    def __init__(self, board, pads, holes, clearance=0.25, edge=0.5, quiet=(), welcome=()):
        """pads: [(net, x, y, w, h)], holes: [(x, y, d)] without copper. quiet: areas (x0, y0, x1, y1) that
        only nets starting with one of `welcome` use freely; the others go around unless it is far."""
        self.x0, self.y0, x1, y1 = board
        self.nx, self.ny = round((x1 - self.x0) / G) + 1, round((y1 - self.y0) / G) + 1
        self.pads, self.holes = pads, holes
        self.clr, self.edge = clearance, edge
        self.welcome = tuple(welcome)
        self.quiet = {(i, j) for i in range(self.nx) for j in range(self.ny)
                      if any(a <= self.x0 + i * G <= c and b <= self.y0 + j * G <= d for a, b, c, d in quiet)}

    def xy(self, c):
        return self.x0 + c[0] * G, self.y0 + c[1] * G

    def blocked(self, net, half, tracks):
        """Cells per layer where a track of this half width can't have its centre."""
        out = [set(), set()]

        def stamp(layers, dist, bx0, by0, bx1, by1):
            m = 3.5
            for i in range(max(0, int((bx0 - m - self.x0) / G)), min(self.nx, int((bx1 + m - self.x0) / G) + 2)):
                for j in range(max(0, int((by0 - m - self.y0) / G)), min(self.ny, int((by1 + m - self.y0) / G) + 2)):
                    if dist(*self.xy((i, j))) < -1e-6:
                        for l in layers:
                            out[l].add((i, j))

        need = half + self.clr
        for pnet, x, y, w, h in self.pads:
            if pnet != net or not net:
                stamp((0, 1), lambda a, b: math.hypot(max(abs(a - x) - w / 2, 0), max(abs(b - y) - h / 2, 0)) - need,
                      x - w / 2, y - h / 2, x + w / 2, y + h / 2)
        for x, y, d in self.holes:
            stamp((0, 1), lambda a, b: math.hypot(a - x, b - y) - d / 2 - need - 0.1, x - d / 2, y - d / 2, x + d / 2, y + d / 2)
        for tnet, layer, w, (ax, ay), (bx, by) in tracks:
            if tnet == net:
                continue

            def seg(a, b):
                dx, dy = bx - ax, by - ay
                l2 = dx * dx + dy * dy
                t = 0 if l2 == 0 else max(0, min(1, ((a - ax) * dx + (b - ay) * dy) / l2))
                return math.hypot(a - ax - t * dx, b - ay - t * dy) - w / 2 - need
            stamp((0, 1) if layer is None else (layer,), seg, min(ax, bx), min(ay, by), max(ax, bx), max(ay, by))
        e = math.ceil((half + self.edge) / G)
        for i in range(self.nx):
            for j in range(self.ny):
                if i < e or j < e or i >= self.nx - e or j >= self.ny - e:
                    out[0].add((i, j))
                    out[1].add((i, j))
        return out

    def path(self, starts, goals, block, vblock, slow=frozenset()):
        """Cheapest path from any start cell to any goal cell: [(layer, cell)]."""
        goal = set(goals)
        gx0, gx1 = min(g[1][0] for g in goal), max(g[1][0] for g in goal)
        gy0, gy1 = min(g[1][1] for g in goal), max(g[1][1] for g in goal)

        def h(c):
            dx, dy = max(gx0 - c[0], c[0] - gx1, 0), max(gy0 - c[1], c[1] - gy1, 0)
            return max(dx, dy) + (SQ2 - 1) * min(dx, dy)
        best = {}
        tie = itertools.count()  # never compare nodes
        heap = [(h(s[1]), next(tie), 0.0, s, None, None) for s in starts]
        heapq.heapify(heap)
        came = {}
        while heap:
            _, _, g, node, prev, pdir = heapq.heappop(heap)
            key = (node, pdir)
            if key in best:
                continue
            best[key] = g
            came[key] = prev
            if node in goal:
                out = []
                while key:
                    out.append(key[0])
                    key = came[key]
                return out[::-1]
            l, (i, j) = node
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
                c = (i + dx, j + dy)
                if not (0 <= c[0] < self.nx and 0 <= c[1] < self.ny) or c in block[l]:
                    continue
                turn = 0
                if pdir:
                    dot = pdir[0] * dx + pdir[1] * dy
                    if dot <= 0:
                        continue  # no 90 degree or sharper corners
                    turn = 0 if pdir == (dx, dy) else 0.6
                cost = g + (SQ2 if dx and dy else 1) * (4 if c in slow else 1) + turn
                heapq.heappush(heap, (cost + h(c), next(tie), cost, (l, c), key, (dx, dy)))
            if (i, j) not in vblock:
                cost = g + VIA_COST
                heapq.heappush(heap, (cost + h((i, j)), next(tie), cost, (1 - l, (i, j)), key, None))
        return None

    def route(self, nets, widths, default):
        """nets: {name: [(x, y), ...]}. Returns (tracks, vias)."""
        def span(n):
            p = nets[n]
            return max(math.dist(a, b) for a in p for b in p)
        order = sorted(nets, key=span)
        for attempt in range(40):
            tracks, vias, failed = [], [], None
            for net in order:
                r = self.route_net(net, nets[net], widths.get(net, default), tracks)
                if r is None:
                    failed = net
                    break
                tracks += r[0]
                tracks += [(net, None, VIA_D, v, v) for v in r[1]]
                vias += [(net, *v) for v in r[1]]
            if failed is None:
                return [t for t in tracks if t[1] is not None], vias
            print("retry, first:", failed)
            order.remove(failed)
            order.insert(0, failed)
        raise SystemExit("could not route " + failed)

    def route_net(self, net, pts, width, tracks):
        block = self.blocked(net, width / 2, tracks)
        vb = self.blocked(net, VIA_D / 2, tracks)
        vblock = vb[0] | vb[1]
        # Vias stay off the pads of their own net too
        for pnet, x, y, w, h in self.pads:
            if pnet == net:
                r = math.ceil((max(w, h) / 2 + 0.6) / G)
                ci, cj = round((x - self.x0) / G), round((y - self.y0) / G)
                vblock |= {(ci + a, cj + b) for a in range(-r, r + 1) for b in range(-r, r + 1)}

        def cell(p):
            return round((p[0] - self.x0) / G), round((p[1] - self.y0) / G)
        snap = {cell(p): p for p in pts}
        done = {(l, cell(pts[0])) for l in (0, 1)}
        left = [p for p in pts[1:]]
        segs, vias = [], []
        while left:
            goals = [(l, cell(p)) for p in left for l in (0, 1)]
            nodes = self.path([s for s in done if s[1] not in block[s[0]]], goals, block, vblock,
                              frozenset() if net.startswith(self.welcome or ("\0",)) else self.quiet)
            if nodes is None:
                return None
            left = [p for p in left if cell(p) != nodes[-1][1]]
            done |= set(nodes) | {(l, nodes[-1][1]) for l in (0, 1)}
            run = [nodes[0]]
            for a, b in zip(nodes, nodes[1:]):
                if a[0] != b[0]:
                    vias.append(self.xy(a[1]))
                    segs += self.merge(net, width, run, snap)
                    run = [b]
                else:
                    run.append(b)
            segs += self.merge(net, width, run, snap)
        return segs, vias

    def merge(self, net, width, run, snap):
        """Joins collinear steps; ends move from the grid to the exact pad centre."""
        pts = [run[0][1]]
        for k in range(1, len(run) - 1):
            a, b, c = run[k - 1][1], run[k][1], run[k + 1][1]
            if (b[0] - a[0], b[1] - a[1]) != (c[0] - b[0], c[1] - b[1]) or b in snap:
                pts.append(b)
        pts.append(run[-1][1])
        out = []
        xy = [self.xy(p) for p in pts]
        for end in (0, -1):
            if pts[end] in snap and math.dist(snap[pts[end]], xy[end]) > 1e-6:
                out.append((net, run[0][0], width, snap[pts[end]], xy[end]))
        return out + [(net, run[0][0], width, a, b) for a, b in zip(xy, xy[1:]) if a != b]
