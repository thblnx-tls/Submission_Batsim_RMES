#!/bin/bash

for i in $(seq 1 512)
do
    python3 experiment/sample300.py "workload_$i.json"
done
