import csv
import sys
import os

def loc_cont_count(workload_id, input_file, output_file):
    total_contiguity = 0
    total_locality = 0
    
    os.makedirs(os.path.dirname(output_file), exist_ok=True)

    # read the csv of metrics
    with open(input_file, mode='r', encoding='utf-8') as f:
        reader = csv.DictReader(f, skipinitialspace=True)
        
        for row in reader:
            total_contiguity += int(row['contiguous'])
            total_locality += int(row['local'])

    # add the calculated line
    with open(output_file, mode='a', encoding='utf-8', newline='') as f:
        writer = csv.writer(f)
        writer.writerow([workload_id, total_contiguity, total_locality])
            

if __name__ == "__main__":
    if len(sys.argv) == 4:
        loc_cont_count(sys.argv[1], sys.argv[3], f"experiment/results/{sys.argv[2]}_metrics.csv")
    else:
        print("Usage: python loc_cont_count.py <id_workload> <algo> <input_file>")