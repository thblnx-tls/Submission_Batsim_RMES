import pandas as pd
import matplotlib.pyplot as plt
import numpy as np
import os

def plot_contiguity_distribution(results_dir='experiment/results/', output_file='contiguity_density.png', gaussian=False):
    try:
        all_files = os.listdir(results_dir)
    except FileNotFoundError:
        print(f"Error: Directory '{results_dir}' not found.")
        return

    metrics_files = [f for f in all_files if f.endswith('_metrics.csv')]
    if 'Fcont_metrics.csv' in metrics_files:
        metrics_files.remove('Fcont_metrics.csv')
    if not metrics_files:
        print("No metrics files found.")
        return

    plt.figure(figsize=(8, 6))

    for f in sorted(metrics_files):
        alg_name = f.replace("_metrics.csv", "")
        filepath = os.path.join(results_dir, f)
        df = pd.read_csv(filepath, skipinitialspace=True)

        data = df['total_contiguity'].dropna().values

        if gaussian:
            mu = np.mean(data)
            std = np.std(data)
            x = np.linspace(data.min(), data.max(), 200)
            pdf = (1 / (std * np.sqrt(2 * np.pi))) * np.exp(-0.5 * ((x - mu) / std) ** 2)
            plt.plot(x, pdf, label=alg_name, linewidth=1)
        else:
            plt.hist(data, bins=20, density=True, alpha=0.5, label=alg_name)
    
    plt.title('Contiguous Jobs Distribution by Algorithm', fontsize=14)
    plt.xlabel('Number of Contiguous Jobs', fontsize=12)
    plt.ylabel('Density', fontsize=12)
    plt.legend()
    plt.grid(True, linestyle='--')
    plt.savefig(output_file)
    
    plt.show()

if __name__ == "__main__":
    plot_contiguity_distribution()