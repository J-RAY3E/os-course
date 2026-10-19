#!/usr/bin/env bash
# Сравнение интрузивности: /usr/bin/time (baseline) vs perf stat vs strace
# Один и тот же внутренний запуск во всех трёх случаях.
set -euo pipefail

CORE=2
N=30
ITER=1
GRAPH="graph-seq.bin"
OUT="task/data/intrusiveness.csv"

EVENTS=cycles,instructions,cache-references,cache-misses,page-faults,minor-faults,major-faults,context-switches
FMT="%e %U %S %w %R"

echo "method,state,run_id,wall_s,user_s,sys_s,ctxsw,minflt" > "$OUT"

for ((i=1; i<=N; i++)); do
    for state in read write; do
        args=("$ITER" "$GRAPH")
        [[ "$state" == "write" ]] && args=(--write "$ITER" "$GRAPH")

        for method in time perf strace; do
            T=$(mktemp); P=$(mktemp); S=$(mktemp)

            case "$method" in
                time)
                    /usr/bin/time -f "$FMT" -o "$T" \
                        taskset -c "$CORE" ./out/graph_traverse "${args[@]}" \
                        >/dev/null 2>&1
                    ;;
                perf)
                    /usr/bin/time -f "$FMT" -o "$T" \
                        perf stat --no-big-num -e "$EVENTS" -o "$P" -- \
                        taskset -c "$CORE" ./out/graph_traverse "${args[@]}" \
                        >/dev/null 2>&1
                    ;;
                strace)
                    /usr/bin/time -f "$FMT" -o "$T" \
                        strace -c -o "$S" \
                        taskset -c "$CORE" ./out/graph_traverse "${args[@]}" \
                        >/dev/null 2>&1
                    ;;
            esac

            echo "$method,$state,$i,$(tr ' ' ',' < "$T")" >> "$OUT"
            rm -f "$T" "$P" "$S"
        done
    done
    echo "iter $i/$N done"
done

echo "=== written to $OUT ==="
