Thibaud SALSON
Casso TOBE
Tom HUREL-ROQUES
# Basim Topic 4 : Contiguity and Locality
---
## Build
```console
meson setup build
ninja -C build
```
---
## Run Algorithms
### the paper presented 5 algorithms :
- #### basic backfilling (basic)
```console
batsim -l ./build/libbcl.so 0 'basic' -p assets/<platform>.xml -w assets/<jobs>.json -e out/basic_
```
- #### best effort contiguity (BEcont)
```console
batsim -l ./build/libbcl.so 0 'BEcont' -p assets/<platform>.xml -w assets/<jobs>.json -e out/BEcont_
```
- #### forced contiguity (Fcont)
```console
batsim -l ./build/libbcl.so 0 'Fcont' -p assets/<platform>.xml -w assets/<jobs>.json -e out/Fcont_
```
- #### best effort locality (BEloc)
```console
batsim -l ./build/libbcl.so 0 'BEloc' -p assets/<platform>.xml -w assets/<jobs>.json -e out/BEloc_
```
- #### forced locality (Floc)
```console
batsim -l ./build/libbcl.so 0 'Floc' -p assets/<platform>.xml -w assets/<jobs>.json -e out/Floc_
```
---
## Prepare datasets
the paper used 512 workloads of 300 jobs taken from the CEA-Curie dataset
first we transformed the dataset to csv while filtering :

- jobs too big (requested hosts > 512)
- null run times

and we modified the submit times of the tasks to have better results on the gantt plot 
```console
python3 experiment/swftocsv.py
```
then we sampled the dataset 512 times 
```console
./experiment/gen_dataset.sh
```
the generated workloads are in experiment/dataset

then we created the platform with 512 machines reparted on 32 clusters of 16 machines
```console
./experiment/gen_platform.py
```


then use launch.sh to start a number (max 512) of bastim scheduelings on the workloads we generated (replace algo by one of basic, BEcont, Fcont, BEloc, Floc)
launch also compute in experiment/results the \<algo>_metrics.csv and the \<algo>_makespan.csv for plotting later
```console
./experiment/launch.sh <algo> 
```

to compute the full workloads on each algorithm do (can take up to 20mins)
```console
./experiment/launch.sh basic 512 > /dev/null 2>&1 & 
./experiment/launch.sh BEcont 512 > /dev/null 2>&1 & 
./experiment/launch.sh Fcont 512 > /dev/null 2>&1 & 
./experiment/launch.sh BEloc 512 > /dev/null 2>&1 & 
./experiment/launch.sh Floc 512 > /dev/null 2>&1 &
```
---
## Visualize results
### Gantt
all plots are in visualization/gantt
to see the algorithm scheduling examples do
- #### Basic
```console
batsim -l ./build/libbcl.so 0 'basic' -p assets/4machine.xml -w assets/10jobs.json -e out/basic_

python3 visualization/gantt.py -j out/basic_jobs.csv --names basic
```
- #### BEcont
```console
batsim -l ./build/libbcl.so 0 'basic' -p assets/4machine.xml -w assets/BEcont.json -e out/basic_
batsim -l ./build/libbcl.so 0 'BEcont' -p assets/4machine.xml -w assets/BEcont.json -e out/BEcont_

python3 visualization/gantt.py -j out/basic_jobs.csv out/BEcont_jobs.csv --names basic BEcont
```
- #### Fcont
```console
batsim -l ./build/libbcl.so 0 'basic' -p assets/4machine.xml -w assets/fcont.json -e out/basic_
batsim -l ./build/libbcl.so 0 'BEcont' -p assets/4machine.xml -w assets/fcont.json -e out/BEcont_ 
batsim -l ./build/libbcl.so 0 'Fcont' -p assets/4machine.xml -w assets/fcont.json -e out/Fcont_

python3 visualization/gantt.py -j out/basic_jobs.csv out/BEcont_jobs.csv out/Fcont_jobs.csv --names basic BEcont Fcont
```
- #### BEloc
```console
batsim -l ./build/libbcl.so 0 'basic' -p assets/asym.xml -w assets/BEloc.json -e out/basic_
batsim -l ./build/libbcl.so 0 'BEloc' -p assets/asym.xml -w assets/BEloc.json -e out/BEloc_ 

python3 visualization/gantt.py -j out/basic_jobs.csv out/BEloc_jobs.csv --names basic BEloc 
```
- #### Floc
```console
batsim -l ./build/libbcl.so 0 'basic' -p assets/2cluster.xml -w assets/floc.json -e out/basic_
batsim -l ./build/libbcl.so 0 'BEloc' -p assets/2cluster.xml -w assets/floc.json -e out/BEloc_ 
batsim -l ./build/libbcl.so 0 'Floc' -p assets/2cluster.xml -w assets/floc.json -e out/Floc_ 

python3 visualization/gantt.py -j out/basic_jobs.csv out/BEloc_jobs.csv out/Floc_jobs.csv --names basic BEloc Floc 
```

### Makespan
plots are in visualization/makespan/
```console
python3 experiment/draw_makespan.py <algo>
```
### Contiguity
plots are in visualization/cont/
to change from gaussian to hisogram change the last line and put gaussian=True in argument of the function
```console
python3 experiment/draw_contiguity.py <algo>
```
### Locality
plots are in visualization/loc/
to change from gaussian to hisogram change the last line and put gaussian=True in argument of the function
```console
python3 experiment/draw_locality.py <algo>
```