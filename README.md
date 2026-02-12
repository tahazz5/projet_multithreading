# Projet C++ Multithreading Avancé (Pédagogique)

Ce mini-projet montre **plusieurs patterns de concurrence** utiles en C++20, avec un code lisible pour apprendre :

1. **Thread Pool** (soumission de tâches avec `std::future`)
2. **Protection lecture/écriture** avec `std::shared_mutex`
3. **Pipeline Producteur/Consommateur** avec file bornée bloquante
4. **Compteurs atomiques** pour des métriques sans verrou global
5. **Parallélisation CPU-bound** (comptage de nombres premiers)

## Build

```bash
cmake -S . -B build
cmake --build build -j
```

## Exécution

```bash
./build/multithreading_avance
```

## Structure

- `src/thread_pool.hpp` : pool de threads générique
- `src/bounded_queue.hpp` : file d'attente thread-safe avec capacité max
- `src/main.cpp` : 3 démonstrations progressives

## Ce que tu peux expérimenter

- Augmenter/diminuer le nombre de producteurs/consommateurs
- Changer la capacité de `BoundedQueue`
- Modifier les `sleep_for` pour simuler des I/O plus lentes/rapides
- Augmenter `max_n` dans le calcul des nombres premiers

Le but n'est pas la performance absolue, mais de **comprendre les mécanismes** et leurs compromis.
