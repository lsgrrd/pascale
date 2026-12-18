"""How much the case bends with the steel bracket on it, and how much air is left.

Linear static finite elements (10-node tetrahedra) of base + load cell + plate + cover, glued where
they touch and standing on the four rubber feet. The load cell is taken as a solid bar: add about
0.5 mm of its own travel. The cover is only held by small screws at its sides, so it passes the load on
but is given no stiffness. Printed PETG: 1500 MPa when new, 600 MPa after months under load (creep).

Run: just case-flexion
"""
import pathlib
import sys
import tempfile

import cadquery as cq
import gmsh
import numpy as np
import scipy.sparse as sp
import scipy.sparse.linalg as sl

import case as c

LOAD = 1.0                      # kg: 0.5 of bracket + cup, portafilter, a hand
OFFSET = 30.0                   # mm the load may sit away from the middle
NEW, OLD, ALUMINIUM, LOOSE = 1500.0, 600.0, 70000.0, 30.0
NU, MESH = 0.36, 6.0


def stiffness(X, T, E):
    """Global matrix for Young's moduli E (MPa), one per element. Node order of gmsh."""
    n = NU
    C = np.diag([1 - 2 * n] * 3 + [(1 - 2 * n) / 2] * 3)
    C[:3, :3] += n
    C /= (1 + n) * (1 - 2 * n)
    G = np.array([[-1, -1, -1], [1, 0, 0], [0, 1, 0], [0, 0, 1.0]])
    edges = [(0, 1), (1, 2), (2, 0), (0, 3), (2, 3), (1, 3)]
    K = np.zeros((len(T), 30, 30))
    for q in range(4):
        L = np.full(4, 0.1381966011)
        L[q] = 0.5854101966
        dN = np.vstack([(4 * L[i] - 1) * G[i] for i in range(4)] + [4 * (L[i] * G[j] + L[j] * G[i]) for i, j in edges])
        J = np.einsum("ni,enj->eij", dN, X[T])
        g = np.einsum("eij,nj->eni", np.linalg.inv(J), dN)
        B = np.zeros((len(T), 6, 30))
        for a in range(3):
            B[:, a, a::3] = g[:, :, a]
        for row, (a, b) in enumerate(((0, 1), (1, 2), (0, 2)), 3):
            B[:, row, a::3], B[:, row, b::3] = g[:, :, b], g[:, :, a]
        K += np.einsum("eki,kl,elj->eij", B, C, B) * (abs(np.linalg.det(J)) / 24 * E)[:, None, None]
    dof = (T[:, :, None] * 3 + np.arange(3)).reshape(len(T), 30)
    N = len(X) * 3
    return sp.csr_matrix((K.ravel(), (np.repeat(dof, 30, 1).ravel(), np.tile(dof, (1, 30)).ravel())), shape=(N, N))


def mesh(shapes, size=MESH):
    """shapes: {name: cadquery}. Returns nodes, elements and the name index of each element."""
    gmsh.initialize()
    gmsh.option.setNumber("General.Terminal", 0)
    occ, vols, count = gmsh.model.occ, [], []
    with tempfile.TemporaryDirectory() as d:
        for n, s in shapes.items():
            f = str(pathlib.Path(d) / f"{n}.step")
            cq.exporters.export(s, f)
            v = occ.importShapes(f)
            vols += v
            count.append(len(v))
    parts = occ.fragment(vols, [])[1]
    occ.synchronize()
    for k, v in (("MeshSizeMax", size), ("MeshSizeMin", size / 2), ("MeshSizeFromCurvature", 0), ("Algorithm3D", 10)):
        gmsh.option.setNumber("Mesh." + k, v)
    gmsh.model.mesh.generate(3)
    gmsh.model.mesh.setOrder(2)
    tags, xyz, _ = gmsh.model.mesh.getNodes()
    X = np.zeros((int(tags.max()) + 1, 3))
    X[tags.astype(int)] = xyz.reshape(-1, 3)
    T, who = [], []
    for k, owner in enumerate(np.repeat(np.arange(len(count)), count)):
        for dim, t in parts[k]:
            if dim == 3:
                e = gmsh.model.mesh.getElements(3, t)[2][0].reshape(-1, 10).astype(int)
                T.append(e)
                who.append(np.full(len(e), owner))
    gmsh.finalize()
    used, T2 = np.unique(np.vstack(T), return_inverse=True)
    return X[used], T2.reshape(-1, 10), np.concatenate(who)


def solve(A, fixed, loads):
    free = np.setdiff1d(np.arange(A.shape[0]), (np.asarray(fixed)[:, None] * 3 + np.arange(3)).ravel())
    lu = sl.splu(A[free][:, free].tocsc(), permc_spec="MMD_AT_PLUS_A", diag_pivot_thresh=0.001,
                 options=dict(SymmetricMode=True))
    for f in loads:
        u = np.zeros(A.shape[0])
        u[free] = lu.solve(f[free])
        yield u.reshape(-1, 3)


def self_test():
    """A 100 x 10 x 10 mm cantilever with 10 N at the tip: beam theory says P L^3 / 3EI + shear."""
    X, T, _ = mesh({n: c.box(x, x + 50, 0, 10, 0, 10) for n, x in (("a", 0), ("b", 50))}, 5)  # two halves, glued
    tip = np.where(X[:, 0] > 99.99)[0]
    f = np.zeros(len(X) * 3)
    f[tip * 3 + 2] = -10 / len(tip)
    u = next(solve(stiffness(X, T, np.full(len(T), NEW)), np.where(X[:, 0] < 0.01)[0], [f]))
    got, theory = -u[tip, 2].mean(), 10 * 100**3 / (3 * NEW * 10**4 / 12) + 10 * 100 * 2 * (1 + NU) / (NEW * 100 * 5 / 6)
    print(f"check, cantilever: {got:.3f} mm, beam theory {theory:.3f} mm")
    if abs(got / theory - 1) > 0.03:
        sys.exit("FAILED: the solver is wrong")


def main():
    self_test()
    top = c.PLATE_Z + c.PLATE_T
    X, T, who = mesh({"base": c.base(), "soporte": c.plate(), "plataforma": c.cover(),
                      "celda": c.cbox(0, c.CELL_Y, c.CELL_L, c.CELL_S, c.CELL_Z, c.CELL_Z + c.CELL_S)})
    at = lambda z: abs(X[:, 2] - z) < 0.01
    feet = np.where(at(0.8) & np.any([np.hypot(X[:, 0] - x, X[:, 1] - y) < 5.3 for x, y in c.FEET], axis=0))[0]
    foot = np.where(at(top + c.SKIN) & (abs(X[:, 0]) <= 52.5) & (abs(X[:, 1] - c.CELL_Y) <= 52.5))[0]
    under = at(c.PLATE_Z)
    bar = at(c.CELL_Z) & (X[:, 0] > c.MOUNT_L - c.CELL_L / 2 + 0.5) & (abs(X[:, 1] - c.CELL_Y) < c.CELL_S / 2 + 0.01)
    x, y = X[foot, 0], X[foot, 1] - c.CELL_Y
    M = np.array([np.ones_like(x), x, y])
    loads, names = [], []
    for name, ox, oy in (("centro", 0, 0), ("izquierda", -OFFSET, 0), ("derecha", OFFSET, 0),
                         ("frente", 0, -OFFSET), ("atrás", 0, OFFSET)):
        f = np.zeros(len(X) * 3)
        f[foot * 3 + 2] = -9.81 * LOAD * (np.linalg.solve(M @ M.T, [1, ox, oy]) @ M)
        loads.append(f)
        names.append(name)

    gap, floor = c.PLATE_Z - c.DECK, c.CELL_Z - c.FLOOR
    print(f"{LOAD:g} kg. Libres: {gap:.1f} mm bajo la plataforma, {floor:.1f} mm bajo la celda")
    print(f"{'carga':10} {'plataforma baja':>22} {'celda baja':>18}   (nueva / con los meses)")
    worst = {}
    for E in (NEW, OLD):
        A = stiffness(X, T, np.choose(who, [E, E, LOOSE, ALUMINIUM]))
        worst[E] = [(-u[under, 2].min(), -u[bar, 2].min()) for u in solve(A, feet, loads)]
    for i, n in enumerate(names):
        (p0, b0), (p1, b1) = worst[NEW][i], worst[OLD][i]
        print(f"{n:10} {p0:10.1f} / {p1:.1f} mm {b0:12.1f} / {b1:.1f} mm")
    if max(p for p, _ in worst[OLD]) > c.TRAVEL[0] or max(b for _, b in worst[OLD]) > floor - 2:
        sys.exit("FAILED: bends more than the space it has")
    print("flexion ok")


if __name__ == "__main__":
    main()
