#!/usr/bin/env python3

import argparse
import matplotlib.pyplot as plt
import random
from evalys.jobset import JobSet
from evalys.visu.legacy import plot_gantt

def main():
    parser = argparse.ArgumentParser(description='Draws a Gantt chart of scheduled jobs')
    parser.add_argument('--jobsCSV', '-j', nargs='+', required=True,
                        help='CSV file(s) containing jobs information')
    parser.add_argument('--names', '-n', nargs='+', default=['Unnamed'],
                        help='Names for each instance when plotting multiple')
    parser.add_argument('--output', '-o',
                        help='Output file (e.g. figure.pdf)')

    args = parser.parse_args()
    nb_instances = len(args.jobsCSV)
    names = args.names

    if len(names) == 1 and nb_instances > 1:
        names = names * nb_instances

    assert len(names) == nb_instances, \
        "Number of names ({}) must match number of instances ({})".format(len(names), nb_instances)

    # Load data
    jobs = [JobSet.from_csv(f) for f in args.jobsCSV]

    # Plot
    fig, ax_list = plt.subplots(nb_instances, sharex=True, sharey=False)
    fig.subplots_adjust(bottom=0.1, right=0.95, top=0.95, left=0.05)

    if nb_instances == 1:
        ax_list = [ax_list]
        
    # Define color palette
    colors = list(plt.cm.tab20.colors)
    random.seed(4)
    random.shuffle(colors)
    
    ax_id = 0
    for i, name in enumerate(names):
        plot_gantt(jobs[i], ax=ax_list[ax_id], title="Gantt chart: {}".format(name),palette=colors)
        ax_id = ax_id + 1

        
    if args.output:
        plt.savefig(args.output)
    else:
        plt.show()

if __name__ == "__main__":
    main()