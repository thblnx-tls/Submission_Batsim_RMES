import csv

input_file = "experiment/CEA-Curie-2011-2.1-cln.swf"
output_file = "experiment/curie.csv"

selected_cols = [0, 1, 3, 7]

with open(input_file, "r") as infile, open(output_file, "w", newline="") as outfile:
    writer = csv.writer(outfile)
    
    # header
    writer.writerow(["job_id", "submit_time", "run_time", "requested_procs"])
    
    for line in infile:
        # skip comments and empty lines
        if line.startswith(";") or not line.strip():
            continue
        
        parts = line.split()
        
        # keep only jobs fitting in the platform
        requested_procs = int(parts[7])
        if requested_procs > 512 or requested_procs < 1:
            continue
        
        
        run_time = int(parts[3])
        if run_time <= 0:
            continue
        
        # found better (more visual on gantt) results with reduced submit time gap 
        submit_time = int(parts[1])
        parts[1] = str(submit_time//10)
        
        selected_data = [parts[i] for i in selected_cols]
        writer.writerow(selected_data)
