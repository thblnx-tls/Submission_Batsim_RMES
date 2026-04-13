import pandas as pd
import matplotlib.pyplot as plt
import numpy as np
import sys

def plot_makespan_regression(file_basic, file_algo,algname):
    df_basic = pd.read_csv(file_basic)
    df_algo = pd.read_csv(file_algo)

    basic = df_basic['makespan'].values
    algo = df_algo['makespan'].values

    # Linear regression using numpy
    slope, intercept = np.polyfit(basic, algo, 1)

    x_line = np.linspace(basic.min(), basic.max(), 300)
    y_line = slope * x_line + intercept

    plt.figure(figsize=(8, 6))
    plt.scatter(basic, algo, alpha=0.6, linewidths=0.4, s=30, label='Workloads')
    plt.plot(x_line, y_line, color='red', linewidth=1.5, label=f'Linear fit')

    plt.title('Makespan comparison')
    plt.xlabel('basic Makespan (seconds)')
    plt.ylabel(f'{algname} Makespan (seconds)')
    plt.grid(True, linestyle='--')
    plt.legend()

    plt.savefig(f'{algname}_makespan.png')
    plt.show()


if __name__ == "__main__":
    algname = 'basic'
    if len(sys.argv) == 2:
        algname = sys.argv[1]        
    plot_makespan_regression('experiment/results/basic_makespan.csv', f'experiment/results/{algname}_makespan.csv',algname)