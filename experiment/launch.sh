#!/bin/bash

# usage ./launch algo n_workloads
# choose algo from basic, BEcont, Fcont, BEloc, Floc
# max n_workloads : 512

echo "workload_id,makespan" > "experiment/results/${1}_makespan.csv"
echo "id_workload,total_contiguity,total_locality" > experiment/results/${1}_metrics.csv
for i in $(seq 1 $2)
do
    batsim -l ./build/libbcl.so 0 "$1" -p "experiment/platform_512_16.xml" -w experiment/dataset/workload_$i.json -e "out/${1}_"

    SCHED="out/${1}_schedule.csv"
    if [ -f $SCHED ]; then
        MAKESPAN=$(tail -n 1 "$SCHED" | cut -d',' -f3)

        echo "$i,$MAKESPAN" >> "experiment/results/${1}_makespan.csv"
    else
        echo "Attention : Fichier $SCHED manquant."
    fi

    METRICS="out/${1}_metrics.csv"
    if [ -f $METRICS ]; then
        python3 experiment/loc_cont_count.py $i $1 $METRICS
    else
        echo "Attention : Fichier $METRICS manquant."
    fi
done