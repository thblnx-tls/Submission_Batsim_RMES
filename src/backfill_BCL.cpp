#include <algorithm>
#include <cstdint>
#include <iostream>
#include <list>
#include <map>
#include <set>
#include <vector>

#include <batprotocol.hpp>
#include <intervalset.hpp>
 
#include "batsim_edc.h"

using namespace batprotocol;

struct SchedJob {
    std::string job_id;
    uint32_t nb_hosts;
    double walltime; // -1 means no limit
    IntervalSet assigned_hosts;
    double start_time;
};

MessageBuilder *mb = nullptr;
bool format_binary = true;
std::list<SchedJob *> *jobs = nullptr;
std::map<std::string, SchedJob *> *running_jobs = nullptr;
IntervalSet *avail = nullptr;
uint32_t platform_nb_hosts = 0;
double current_time = 0.0;

std::string algo;               // algo used : choose from: basic, BEcont, Fcont, BEloc, Floc
static FILE *metrics = nullptr; // file for locality and contiguity tracking

static std::map<int, int> host_to_cluster;            // host id -> cluster id
static std::map<std::string, int> cluster_name_to_id; // cluster name -> cluster id
static int next_cluster_id = 0;
static uint32_t cluster_size = 1; // hosts per cluster (uniform platform assumed)

uint8_t batsim_edc_init(const uint8_t *data, uint32_t size, uint32_t flags) {
    format_binary = ((flags & BATSIM_EDC_FORMAT_BINARY) != 0);
    if ((flags & (BATSIM_EDC_FORMAT_BINARY | BATSIM_EDC_FORMAT_JSON)) != flags) {
        printf("Unknown flags used, cannot initialize myself.\n");
        return 1;
    }

    mb = new MessageBuilder(!format_binary);
    jobs = new std::list<SchedJob *>();
    running_jobs = new std::map<std::string, SchedJob *>();
    avail = new IntervalSet();

    const std::set<std::string> valid_algos = {"basic", "BEcont", "Fcont", "BEloc", "Floc"};
    algo = std::string((const char *)data, size);

    if (valid_algos.find(algo) == valid_algos.end()) {
        std::cout << "Error invalid algo choice " << algo << std::endl;
        std::cout << "Choose from : basic, BEcont, Fcont, BEloc, Floc" << std::endl;
        return -1;
    }

    std::cout << "Algo used : " << algo << std::endl;

    std::string filename = "out/" + algo + "_metrics.csv";
    metrics = fopen(filename.c_str(), "w");
    fprintf(metrics, "job_id,contiguous,local\n");

    return 0;
}

uint8_t batsim_edc_deinit() {
    delete mb;
    mb = nullptr;

    if (jobs != nullptr) {
        for (auto *j : *jobs)
            delete j;
        delete jobs;
        jobs = nullptr;
    }
    if (running_jobs != nullptr) {
        for (auto &[id, j] : *running_jobs)
            delete j;
        delete running_jobs;
        running_jobs = nullptr;
    }
    if (avail != nullptr) {
        delete avail;
        avail = nullptr;
    }
    if (metrics != nullptr) {
        fclose(metrics);
        metrics = nullptr;
    }
    host_to_cluster.clear();
    cluster_name_to_id.clear();
    next_cluster_id = 0;

    return 0;
}

static std::string get_prefix(const std::string &name) {
    auto pos = name.rfind('_');
    if (pos == std::string::npos) {
        return name;
    }
    return name.substr(0, pos);
}

// create cluster id
static int cluster_id_for_name(const std::string &host_name) {
    std::string cname = get_prefix(host_name);
    auto it = cluster_name_to_id.find(cname);
    if (it != cluster_name_to_id.end())
        return it->second;
    int id = next_cluster_id++;
    cluster_name_to_id[cname] = id;
    return id;
}

// build the host to cluster map
static void build_cluster_map(
    const flatbuffers::Vector<flatbuffers::Offset<batprotocol::fb::Host>> *hosts) {
    if (!hosts)
        return;
    for (unsigned int i = 0; i < hosts->size(); ++i) {
        auto h = (*hosts)[i];
        host_to_cluster[h->id()] = cluster_id_for_name(h->name()->str());
    }

    // count hosts per cluster and init cluster size
    std::map<int, uint32_t> count;
    for (auto &[h, cid] : host_to_cluster)
        count[cid]++;
    if (!count.empty())
        cluster_size = count.begin()->second;
}

// group every processor in pool by cluster id.
static std::map<int, std::vector<int>> group_by_cluster(const IntervalSet &pool) {
    std::map<int, std::vector<int>> cmap;
    for (auto it = pool.intervals_begin(); it != pool.intervals_end(); ++it)
        for (int h = it->lower(); h <= it->upper(); ++h) {
            auto cit = host_to_cluster.find(h);
            cmap[(cit != host_to_cluster.end()) ? cit->second : 0].push_back(h);
        }
    return cmap;
}

static void write_metrics(const std::string &job_id, const IntervalSet &alloc) {
    if (metrics == nullptr)
        return;
    // contiguity : count stored intervals.
    int n_intervals = 0;
    for (auto it = alloc.intervals_begin(); it != alloc.intervals_end(); ++it)
        ++n_intervals;
    int contiguous = (n_intervals <= 1) ? 1 : 0;

    // locality count distinct clusters and compare to the number of required hosts divided by cluster_size
    std::set<int> unique_clusters;
    for (auto it = alloc.intervals_begin(); it != alloc.intervals_end(); ++it) {
        for (int h = it->lower(); h <= it->upper(); ++h) {
            auto cit = host_to_cluster.find(h);
            int cid = 0;
            if (cit != host_to_cluster.end()) {
                cid = cit->second;
            }
            unique_clusters.insert(cid);
        }
    }
    int clusters_used = unique_clusters.size();
    
    uint32_t nb_hosts = alloc.size();

    int min_clusters_required = 1;
    if (cluster_size > 0) {
        min_clusters_required = (nb_hosts + cluster_size - 1) / cluster_size; // integer division rounded up
    }

    int locality = 0;
    if (clusters_used <= min_clusters_required) {
        locality = 1;
    }
    
    fprintf(metrics, "%s,%d,%d\n", job_id.c_str(), contiguous, locality);
}

// compute the earliest time at which nb_hosts processors become available.
struct Reservation {
    double start_time;
    IntervalSet available; // all free processors at start_time
};

static Reservation compute_reservation(uint32_t nb_hosts) {
    // can we start right now
    if (avail->size() >= nb_hosts)
        return {current_time, *avail};

    // get the end time of running jobs and sort it 
    std::vector<std::pair<double, SchedJob *>> completions;
    completions.reserve(running_jobs->size());
    for (auto &[jid, job] : *running_jobs) {
        if (job->walltime > 0)
            completions.push_back({job->start_time + job->walltime, job});
    }
    std::sort(completions.begin(), completions.end(),
              [](auto &a, auto &b) { return a.first < b.first; });

    // iterate untill we have enough procs
    IntervalSet cur = *avail;
    for (auto &[end_time, job] : completions) {
        cur += job->assigned_hosts;
        if (cur.size() >= nb_hosts)
            return {end_time, cur};
    }

    // never reached (if well formed datasets)
    return {0, IntervalSet()};
}

static IntervalSet basic(const IntervalSet &pool, uint32_t nb_hosts) {
    return pool.left(nb_hosts);
}

static IntervalSet contiguous(const IntervalSet &pool, uint32_t nb_hosts, bool BE) {
    if (pool.is_empty() || nb_hosts == 0)
        return IntervalSet();

    auto it = pool.intervals_begin();

    // start tracking the first potential block
    int first_rank = it->lower();
    uint32_t current_len = 0;

    auto temp = it;

    for (; it != pool.intervals_end(); ++it) {
        // if it's the very first interval OR it's contiguous with the previous one
        if (it == pool.intervals_begin() || it->lower() == temp->upper() + 1) {
            current_len += it->upper() - it->lower() + 1;
        } else {
            // reset to a new potential starting block
            first_rank = it->lower();
            current_len = it->upper() - it->lower() + 1;
        }

        if (current_len >= nb_hosts) {
            return IntervalSet(IntervalSet::ClosedInterval(first_rank, first_rank + nb_hosts - 1));
        }
        temp = it;
    }

    if (BE) {
        return pool.left(nb_hosts);
    }

    return IntervalSet();
}


static IntervalSet local(const IntervalSet &pool, uint32_t nb_hosts, bool BE) {
    if (pool.is_empty() || nb_hosts == 0)
        return IntervalSet();

    // group and sort avaliable clusters by size 
    std::map<int, std::vector<int>> cmap = group_by_cluster(pool);
    std::vector<std::vector<int>> clusters;
    for (auto const &[cid, procs] : cmap)
        clusters.push_back(procs);
    std::sort(clusters.begin(), clusters.end(), [](const std::vector<int> &a, const std::vector<int> &b) { return a.size() > b.size(); });

    bool single_cluster_fits_now = !clusters.empty() && clusters[0].size() >= nb_hosts;

    if (!BE && !single_cluster_fits_now) {
        // no cluster is large enough right now.
        // check if it is on all platform (cluster_size < nb_host) and if it is the case we use multiple clusters else reject time-slice
        if (nb_hosts <= cluster_size) {
            return IntervalSet();
        }
        // else: nb_hosts exceeds ALL clusters on the platform -> we will use multiple
    }

    // allocate greedily from largest clusters first
    IntervalSet result;
    uint32_t collected = 0;
    for (const auto &cluster_procs : clusters) {
        for (int proc_id : cluster_procs) {
            result.insert(proc_id);
            if (++collected == nb_hosts)
                break;
        }
        if (collected == nb_hosts)
            break;
    }

    if (collected == nb_hosts)
        return result;

    if (BE) {
        return pool.left(nb_hosts);
    }

    return IntervalSet();
}

static IntervalSet algo_choice(const IntervalSet &pool, uint32_t nb_hosts) {
    if (algo == "basic") {
        return basic(pool, nb_hosts);
    } else if (algo == "BEcont") {
        return contiguous(pool, nb_hosts, true);
    } else if (algo == "Fcont") {
        return contiguous(pool, nb_hosts, false);
    } else if (algo == "BEloc") {
        return local(pool, nb_hosts, true);
    } else { // Floc
        return local(pool, nb_hosts, false);
    }
}

static void schedule_jobs() {
    if (jobs->empty())
        return;

    // fcfs
    while (!jobs->empty()) {
        SchedJob *front = jobs->front();
        if (avail->size() < front->nb_hosts)
            break;

        // attempt allocation based on the chosen algorithm
        IntervalSet allocated = algo_choice(*avail, front->nb_hosts);

        // time slice rejected
        if (allocated.size() == 0) {
            break;
        }

        jobs->pop_front();
        front->assigned_hosts = allocated;
        front->start_time = current_time;
        *avail -= allocated;
        (*running_jobs)[front->job_id] = front;
        mb->add_execute_job(front->job_id, allocated.to_string_hyphen());
        write_metrics(front->job_id, allocated);
    }

    if (jobs->empty())
        return;

    // backfill
    SchedJob *front = jobs->front();

    Reservation res = compute_reservation(front->nb_hosts);

    double res_time;
    res_time = res.start_time;

    // compute the free space at the reservation time.
    IntervalSet hosts_at_res = *avail;
    for (auto &[jid, job] : *running_jobs) {
        if (job->walltime > 0 && job->start_time + job->walltime <= res_time)
            hosts_at_res += job->assigned_hosts;
    }

    for (auto it = std::next(jobs->begin()); it != jobs->end();) {
        SchedJob *candidate = *it;

        if (candidate->nb_hosts > avail->size()) {
            ++it;
            continue;
        }

        bool safe = false;
        if (candidate->walltime > 0 && current_time + candidate->walltime <= res_time) {
            // candidate finishes before the reservation — always safe.
            safe = true;
        } else {
            // candidate runs into the reservation window
            if (hosts_at_res.size() >= front->nb_hosts + candidate->nb_hosts) {
                safe = true;
            }
        }

        if (!safe) {
            ++it;
            continue;
        }

        // attempt allocation for the backfill candidate
        IntervalSet allocated = algo_choice(*avail, candidate->nb_hosts);

        if (allocated.is_empty()) {
            ++it;
            continue;
        }

        it = jobs->erase(it);
        candidate->assigned_hosts = allocated;
        candidate->start_time = current_time;
        *avail -= allocated;

        bool finishes_before_res =
            candidate->walltime > 0 &&
            current_time + candidate->walltime <= res_time;
        if (!finishes_before_res)
            hosts_at_res -= allocated;

        (*running_jobs)[candidate->job_id] = candidate;
        mb->add_execute_job(candidate->job_id, allocated.to_string_hyphen());
        write_metrics(candidate->job_id, allocated);
    }
}

uint8_t batsim_edc_take_decisions(
    const uint8_t *what_happened,
    uint32_t what_happened_size,
    uint8_t **decisions,
    uint32_t *decisions_size) {
    (void)what_happened_size;

    auto *parsed = deserialize_message(*mb, !format_binary, what_happened);
    mb->clear(parsed->now());
    current_time = parsed->now();

    auto nb_events = parsed->events()->size();
    for (unsigned int i = 0; i < nb_events; ++i) {
        auto event = (*parsed->events())[i];
        printf("backfill_%s received event type='%s'\n", algo.c_str(), batprotocol::fb::EnumNamesEvent()[event->event_type()]);

        switch (event->event_type()) {

        case fb::Event_BatsimHelloEvent:
            mb->add_edc_hello("backfill", "0.1.0");
            break;

        case fb::Event_SimulationBeginsEvent: {
            auto sb = event->event_as_SimulationBeginsEvent();
            platform_nb_hosts = sb->computation_host_number();
            avail->insert(IntervalSet::ClosedInterval(0, platform_nb_hosts - 1));
            // Build host → cluster mapping from host names provided by batsim.
            build_cluster_map(sb->computation_hosts());
        } break;

        case fb::Event_JobSubmittedEvent: {
            auto pj = event->event_as_JobSubmittedEvent();
            auto job = new SchedJob();
            job->job_id = pj->job_id()->str();
            job->nb_hosts = pj->job()->resource_request();
            job->walltime = pj->job()->walltime(); // -1 = no limit
            job->start_time = -1.0;

            if (job->nb_hosts > platform_nb_hosts) {
                // reject immediately because the job will never fit (shouldnt be used if well formed dataset)
                mb->add_reject_job(job->job_id);
                delete job;
            } else {
                jobs->push_back(job);
            }
        } break;

        case fb::Event_JobCompletedEvent: {
            std::string jid =
                event->event_as_JobCompletedEvent()->job_id()->str();
            auto it = running_jobs->find(jid);
            if (it != running_jobs->end()) {
                SchedJob *finished = it->second;
                *avail += finished->assigned_hosts;
                running_jobs->erase(it);
                delete finished;
            }
        } break;

        default:
            break;
        }
    }

    schedule_jobs();

    mb->finish_message(parsed->now());
    serialize_message(*mb, !format_binary, const_cast<const uint8_t **>(decisions), decisions_size);
    return 0;
}