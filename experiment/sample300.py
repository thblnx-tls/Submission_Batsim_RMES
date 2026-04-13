import pandas as pd
import json
import sys
import os

def csv_to_batsim_json(input_csv, output_json, num_jobs=300, nb_res=512):
    if not os.path.exists(input_csv):
        print(f"Error: {input_csv} not found.")
        return

    df = pd.read_csv(input_csv)
    
    # sample 300 random jobs
    df_sample = df.sample(n=num_jobs).copy()
    
    # normalize (to start at 0) and sort by submission times
    df_sample = df_sample.sort_values(by='submit_time')
    start_offset = df_sample['submit_time'].min()
    df_sample['subtime_norm'] = df_sample['submit_time'] - start_offset



    jobs_list = []
    profiles_dict = {}

    for _, row in df_sample.iterrows():
        # Using the columns from your CSV: job_id, submit_time, run_time, requested_procs
        job_id = str(int(row['job_id']))
        res = int(row['requested_procs'])
        subtime = int(row['subtime_norm'])
        walltime = int(row['run_time'])
        profile_name = f"{walltime}UT"

        jobs_list.append({
            "id": job_id,
            "res": res,
            "subtime": subtime,
            "walltime": walltime,
            "profile": profile_name
        })

        if profile_name not in profiles_dict:
            profiles_dict[profile_name] = {"type": "delay", "delay": walltime}

    workload = {
        "description": f"Random sample from {input_csv}",
        "nb_res": nb_res,
        "jobs": jobs_list,
        "profiles": profiles_dict
    }

    with open(output_json, 'w') as f:
        json.dump(workload, f, indent=2)

if __name__ == "__main__":
    # get filename from command line argument to be able to automate sampling with bash
    target_filename = 'random_workload.json'
    if len(sys.argv) == 2:
        target_filename = sys.argv[1]
    csv_to_batsim_json('./experiment/curie.csv', f"./experiment/dataset/{target_filename}")