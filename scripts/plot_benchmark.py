"""Замеры Дейкстры ЛР-3 и графики по ним.

Использование:
    python scripts/plot_benchmark.py --run cmake-build-release/Laba3_sem3.exe [папка_для_картинок]
        запускает замеры (пункт 12 меню), сохраняет CSV рядом с exe и строит графики
    python scripts/plot_benchmark.py benchmark.csv [папка_для_картинок]
        только графики по готовому CSV

Параметры замеров для --run (необязательные):
    --min 100 --max 1000 --step 300 --reps 5 --seed 42

Строит две картинки: время от числа вершин и время от числа рёбер. Панели: ориентированный /
неориентированный граф, разреженный / плотный. Линия на каждый вариант Дейкстры (медиана),
полоса вокруг неё - от минимума до максимума. Нужен только matplotlib:  pip install matplotlib
python scripts/plot_benchmark.py --run cmake-build-release/Laba3_sem3.exe plots
"""
import argparse
import csv
import os
import subprocess
import sys
from collections import defaultdict

import matplotlib

matplotlib.use("Agg")  # без окна - сразу в файлы
import matplotlib.pyplot as plt

KINDS = ["directed", "undirected"]
DENSITIES = ["sparse", "dense"]
NAMES = {
    "directed": "ориентированный",
    "undirected": "неориентированный",
    "sparse": "разреженный (E ≈ 3V)",
    "dense": "плотный (половина возможных рёбер)",
    "linear_scan": "перебор, O(V² + E)",
    "binary_heap": "куча, O((V + E) log V)",
}
X_AXES = [("vertices", "Число вершин V"), ("edges", "Число рёбер E")]


def compiler_env(exe):
    # exe, собранный MinGW из CLion, ищет libstdc++-6.dll рядом с компилятором. CLion добавляет эту
    # папку в PATH сам, а обычная консоль - нет. Берём путь к компилятору из CMakeCache.txt рядом с exe.
    env = os.environ.copy()
    cache = os.path.join(os.path.dirname(exe), "CMakeCache.txt")
    if os.path.exists(cache):
        with open(cache, encoding="utf-8", errors="replace") as f:
            for line in f:
                if line.startswith("CMAKE_CXX_COMPILER:"):
                    compiler_dir = os.path.dirname(line.split("=", 1)[1].strip())
                    env["PATH"] = compiler_dir + os.pathsep + env.get("PATH", "")
                    break
    return env


def run_benchmark(exe, args, csv_path):
    # Ответы на вопросы меню по порядку: пункт 12, параметры, путь к CSV, затем 0 - выход.
    answers = ["12", args.min, args.max, args.step, args.reps, args.seed, csv_path, "0"]
    text = "\n".join(str(a) for a in answers) + "\n"
    print("running", exe, "...")
    result = subprocess.run([exe], input=text, text=True, capture_output=True, env=compiler_env(exe))
    if result.returncode != 0 or not os.path.exists(csv_path):
        print(result.stdout[-2000:])
        print(result.stderr[-2000:])
        if result.returncode in (0xC0000135, -0x3FFFFECB):  # STATUS_DLL_NOT_FOUND
            sys.exit("benchmark failed: exe не нашёл DLL MinGW (libstdc++-6.dll и др.). "
                     "Добавьте папку bin компилятора в PATH или пересоберите проект.")
        sys.exit(f"benchmark failed, exit code {result.returncode}")
    for line in result.stdout.splitlines():
        if any(key in line for key in ("Benchmark completed", "Saved CSV", "Could not", "Invalid",
                                       "Too many", "must be positive")):
            print(line)


def load(path):
    # data[kind][density][algorithm] -> список (vertices, edges, min, median, max, reachable)
    data = defaultdict(lambda: defaultdict(lambda: defaultdict(list)))
    build = None
    with open(path, newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            build = row["build"]
            data[row["kind"]][row["density"]][row["algorithm"]].append((
                int(row["vertices"]), int(row["edges"]),
                float(row["min_ms"]), float(row["median_ms"]), float(row["max_ms"]),
                int(row["reachable_vertices"])))
    return data, build


def warn_small_reach(data):
    # Если из начальной вершины достижима малая часть графа, замер почти ничего не измеряет.
    for kind, densities in data.items():
        for density, algorithms in densities.items():
            for v, e, *_, reachable in next(iter(algorithms.values())):
                if reachable < v / 2:
                    print(f"warning: {kind}/{density}, V={v}: reachable only {reachable} of {v} vertices")


def plot(data, build, out_dir):
    os.makedirs(out_dir, exist_ok=True)
    saved = []
    for x_index, (x_name, x_title) in enumerate(X_AXES):
        fig, axes = plt.subplots(2, 2, figsize=(13, 9))
        for row_axes, kind in zip(axes, KINDS):
            for ax, density in zip(row_axes, DENSITIES):
                for algorithm, points in sorted(data[kind][density].items()):
                    points.sort()
                    xs = [p[x_index] for p in points]
                    ax.plot(xs, [p[3] for p in points], marker="o", label=NAMES.get(algorithm, algorithm))
                    ax.fill_between(xs, [p[2] for p in points], [p[4] for p in points], alpha=0.2)
                ax.set_title(f"{NAMES[kind]}, {NAMES[density]}")
                ax.set_xlabel(x_title)
                ax.set_ylabel("Время, мс (медиана)")
                ax.grid(True, alpha=0.3)
                ax.legend()
        fig.suptitle(f"Дейкстра: перебор и куча ({build} build)")
        fig.tight_layout()
        path = os.path.join(out_dir, f"dijkstra_by_{x_name}.png")
        fig.savefig(path, dpi=120)
        plt.close(fig)
        saved.append(path)
    return saved


def main():
    parser = argparse.ArgumentParser(usage=__doc__)
    parser.add_argument("source", help="CSV с замерами или (с --run) путь к Laba3_sem3.exe")
    parser.add_argument("out_dir", nargs="?", help="папка для картинок")
    parser.add_argument("--run", action="store_true", help="сначала запустить замеры")
    parser.add_argument("--min", type=int, default=100)
    parser.add_argument("--max", type=int, default=1000)
    parser.add_argument("--step", type=int, default=300)
    parser.add_argument("--reps", type=int, default=5)
    parser.add_argument("--seed", type=int, default=42)
    args = parser.parse_args()

    if args.run:
        exe = os.path.abspath(args.source)
        csv_path = os.path.join(os.path.dirname(exe), "dijkstra_benchmark.csv")
        run_benchmark(exe, args, csv_path)
    else:
        csv_path = args.source
    out_dir = args.out_dir or os.path.splitext(csv_path)[0] + "_plots"

    data, build = load(csv_path)
    warn_small_reach(data)
    for path in plot(data, build, out_dir):
        print("saved", path)


if __name__ == "__main__":
    main()
