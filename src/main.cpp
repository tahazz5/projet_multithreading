#include "bounded_queue.hpp"
#include "thread_pool.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <map>
#include <mutex>
#include <numeric>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

class WordIndex {
public:
    void merge_counts(const std::unordered_map<std::string, std::size_t>& local_counts) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        for (const auto& [word, count] : local_counts) {
            counts_[word] += count;
        }
    }

    std::vector<std::pair<std::string, std::size_t>> top(std::size_t n) const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        std::vector<std::pair<std::string, std::size_t>> items(counts_.begin(), counts_.end());
        std::sort(items.begin(), items.end(), [](const auto& lhs, const auto& rhs) {
            return lhs.second > rhs.second;
        });
        if (items.size() > n) {
            items.resize(n);
        }
        return items;
    }

private:
    mutable std::shared_mutex mutex_;
    std::unordered_map<std::string, std::size_t> counts_;
};

std::vector<std::string> split_words(const std::string& text) {
    std::vector<std::string> words;
    std::string clean;
    clean.reserve(text.size());

    for (char c : text) {
        if (std::isalpha(static_cast<unsigned char>(c))) {
            clean.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        } else {
            clean.push_back(' ');
        }
    }

    std::istringstream iss(clean);
    std::string w;
    while (iss >> w) {
        words.push_back(std::move(w));
    }
    return words;
}

bool is_prime(std::uint64_t n) {
    if (n < 2) return false;
    if (n % 2 == 0) return n == 2;
    for (std::uint64_t d = 3; d * d <= n; d += 2) {
        if (n % d == 0) return false;
    }
    return true;
}

void demo_pool_and_shared_mutex() {
    std::cout << "\n=== Demo 1: ThreadPool + shared_mutex (indexation de mots) ===\n";

    std::vector<std::string> documents = {
        "Le multithreading permet d'utiliser plusieurs coeurs CPU en parallele.",
        "Un thread pool evite de creer et detruire des threads en boucle.",
        "shared_mutex autorise plusieurs lecteurs en meme temps, un seul ecrivain.",
        "condition_variable permet de synchroniser les producteurs et consommateurs.",
        "Les atomics reduisent les couts de synchronisation pour certains compteurs."
    };

    const std::size_t thread_count = std::max<std::size_t>(2, std::thread::hardware_concurrency());
    ThreadPool pool(thread_count);
    WordIndex index;

    std::atomic<bool> running{true};
    std::thread observer([&] {
        while (running.load(std::memory_order_relaxed)) {
            auto top_words = index.top(3);
            std::cout << "[observer] top mots: ";
            for (const auto& [word, count] : top_words) {
                std::cout << word << ":" << count << " ";
            }
            std::cout << '\n';
            std::this_thread::sleep_for(std::chrono::milliseconds(120));
        }
    });

    std::vector<std::future<void>> futures;
    futures.reserve(documents.size());

    for (const auto& doc : documents) {
        futures.push_back(pool.submit([&index, doc] {
            std::unordered_map<std::string, std::size_t> local_counts;
            for (const auto& w : split_words(doc)) {
                ++local_counts[w];
                std::this_thread::sleep_for(std::chrono::milliseconds(8));
            }
            index.merge_counts(local_counts);
        }));
    }

    for (auto& f : futures) {
        f.get();
    }

    running.store(false, std::memory_order_relaxed);
    observer.join();

    std::cout << "Top final:\n";
    for (const auto& [word, count] : index.top(10)) {
        std::cout << "  - " << std::setw(14) << std::left << word << " -> " << count << '\n';
    }
}

void demo_bounded_queue_pipeline() {
    std::cout << "\n=== Demo 2: Pipeline Producteur/Consommateur (BoundedQueue) ===\n";

    constexpr std::size_t producer_count = 2;
    constexpr std::size_t consumer_count = 3;
    constexpr int items_per_producer = 30;

    BoundedQueue<int> queue(12);
    std::atomic<int> produced{0};
    std::atomic<int> consumed{0};
    std::atomic<long long> sum{0};

    std::vector<std::thread> producers;
    for (std::size_t p = 0; p < producer_count; ++p) {
        producers.emplace_back([&, p] {
            for (int i = 1; i <= items_per_producer; ++i) {
                int value = static_cast<int>(p * 1000) + i;
                queue.push(value);
                produced.fetch_add(1, std::memory_order_relaxed);
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        });
    }

    std::vector<std::thread> consumers;
    for (std::size_t c = 0; c < consumer_count; ++c) {
        consumers.emplace_back([&, c] {
            (void)c;
            while (true) {
                auto item = queue.pop();
                if (!item.has_value()) {
                    break;
                }
                sum.fetch_add(*item, std::memory_order_relaxed);
                consumed.fetch_add(1, std::memory_order_relaxed);
                std::this_thread::sleep_for(std::chrono::milliseconds(7));
            }
        });
    }

    for (auto& p : producers) {
        p.join();
    }
    queue.close();

    for (auto& c : consumers) {
        c.join();
    }

    std::cout << "Total produits : " << produced.load() << '\n';
    std::cout << "Total consommes: " << consumed.load() << '\n';
    std::cout << "Somme finale   : " << sum.load() << '\n';
}

void demo_parallel_prime_counter() {
    std::cout << "\n=== Demo 3: Calcul CPU-bound parallelise (nombres premiers) ===\n";

    const std::uint64_t max_n = 300000;
    const std::size_t parts = std::max<std::size_t>(2, std::thread::hardware_concurrency());
    ThreadPool pool(parts);

    std::vector<std::future<std::size_t>> tasks;
    tasks.reserve(parts);

    const std::uint64_t chunk = max_n / parts;
    for (std::size_t i = 0; i < parts; ++i) {
        const std::uint64_t begin = i * chunk + 1;
        const std::uint64_t end = (i + 1 == parts) ? max_n : (i + 1) * chunk;

        tasks.push_back(pool.submit([begin, end] {
            std::size_t local = 0;
            for (std::uint64_t n = begin; n <= end; ++n) {
                if (is_prime(n)) {
                    ++local;
                }
            }
            return local;
        }));
    }

    std::size_t total = 0;
    for (auto& t : tasks) {
        total += t.get();
    }

    std::cout << "Nombre de premiers <= " << max_n << " : " << total << '\n';
}

int main() {
    std::cout << "Projet C++ multithreading avance (educatif)\n";
    std::cout << "Hardware concurrency detectee: " << std::thread::hardware_concurrency() << "\n";

    demo_pool_and_shared_mutex();
    demo_bounded_queue_pipeline();
    demo_parallel_prime_counter();

    std::cout << "\nTermine. Explore le code et modifie les tailles/latences pour observer l'impact.\n";
    return 0;
}
