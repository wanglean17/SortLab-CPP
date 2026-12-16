#include "core/algorithms/AlgorithmRegistry.h"

#include <vector>

#include "core/algorithms/BubbleSort.h"
#include "core/algorithms/CocktailShakerSort.h"
#include "core/algorithms/CombSort.h"
#include "core/algorithms/CountingSort.h"
#include "core/algorithms/GnomeSort.h"
#include "core/algorithms/HeapSort.h"
#include "core/algorithms/InsertionSort.h"
#include "core/algorithms/IntroSort.h"
#include "core/algorithms/MergeSort.h"
#include "core/algorithms/ParallelMergeSort.h"
#include "core/algorithms/QuickSort.h"
#include "core/algorithms/RadixSort.h"
#include "core/algorithms/SelectionSort.h"
#include "core/algorithms/ShellSort.h"
#include "core/algorithms/StdBaselines.h"
#include "core/algorithms/TimSort.h"

namespace sortlab {

namespace {

struct RegistryStorage {
    // Base 6
    BubbleSort bubble;
    SelectionSort selection;
    InsertionSort insertion;
    MergeSort merge;
    QuickSort quick;
    HeapSort heap;

    // Additional 5
    CocktailShakerSort cocktail;
    CombSort comb;
    GnomeSort gnome;
    CountingSort counting;
    RadixSort radix;

    // Advanced / hybrid / parallel 4
    ShellSort shell;
    IntroSort intro;
    TimSort tim;
    ParallelMergeSort parallelMerge;

    // 2 STL baselines
    StdSortBaseline stdSort;
    StdStableSortBaseline stdStableSort;

    std::vector<ISortAlgorithm*> all;
    std::vector<ISortAlgorithm*> investigated;
    std::vector<ISortAlgorithm*> baselines;

    RegistryStorage() {
        investigated = {
            &bubble,   &selection, &insertion, &merge,  &quick, &heap,
            &cocktail, &comb,      &gnome,     &counting, &radix,
            &shell,    &intro,     &tim,       &parallelMerge,
        };
        baselines = {
            &stdSort,
            &stdStableSort,
        };
        all.reserve(investigated.size() + baselines.size());
        for (ISortAlgorithm* algo : investigated) all.push_back(algo);
        for (ISortAlgorithm* algo : baselines) all.push_back(algo);
    }
};

RegistryStorage& storage() {
    static RegistryStorage s;
    return s;
}

}  // namespace

std::span<ISortAlgorithm* const> AlgorithmRegistry::all() {
    return storage().all;
}

std::span<ISortAlgorithm* const> AlgorithmRegistry::investigated() {
    return storage().investigated;
}

std::span<ISortAlgorithm* const> AlgorithmRegistry::baselines() {
    return storage().baselines;
}

ISortAlgorithm* AlgorithmRegistry::findById(std::string_view id) noexcept {
    for (ISortAlgorithm* algo : storage().all) {
        if (algo->id() == id) {
            return algo;
        }
    }
    return nullptr;
}

}  // namespace sortlab
