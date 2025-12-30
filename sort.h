#include <vector>
#include <algorithm>
#include <stdexcept>
#include <cstdint>
#include <bsoncxx/oid.hpp>
#include <bsoncxx/oid.hpp>


// ====== Для uint32_t ======
inline uint8_t get_byte(uint32_t x, int byte_index) {
    return (x >> (8 * byte_index)) & 0xFF;
}

void radix_sort_uint32(std::vector<uint32_t>& arr) {
    if (arr.empty()) return;
    // константы под тип uint32_t
    const int BYTE_COUNT = 4;
    const int BUCKET_COUNT = 256;

    std::vector<uint32_t> output(arr.size());

    for (int byte = 0; byte < BYTE_COUNT; ++byte) {
        std::vector<int> count(BUCKET_COUNT, 0);

        for (uint32_t x : arr) {
            count[get_byte(x, byte)]++;
        }

        for (int i = 1; i < BUCKET_COUNT; ++i) {
            count[i] += count[i - 1];
        }

        for (int i = arr.size() - 1; i >= 0; --i) {
            uint8_t b = get_byte(arr[i], byte);
            output[count[b] - 1] = arr[i];
            count[b]--;
        }

        arr.swap(output);
    }
}

inline uint8_t get_byte(const bsoncxx::oid& id, int byte_index) {
    return id.bytes()[byte_index];
}

void radix_sort_oid(std::vector<bsoncxx::oid>& arr) {
    if (arr.empty()) return;

    const int BYTE_COUNT = 12;
    const int BUCKET_COUNT = 256;
    std::vector<bsoncxx::oid> output(arr.size());

    for (int byte = BYTE_COUNT - 1; byte >= 0; --byte) {
        std::vector<int> count(BUCKET_COUNT, 0);

        for (const auto& id : arr) {
            count[get_byte(id, byte)]++;
        }

        for (int i = 1; i < BUCKET_COUNT; ++i) {
            count[i] += count[i - 1];
        }

        for (int i = arr.size() - 1; i >= 0; --i) {
            uint8_t b = get_byte(arr[i], byte);
            output[count[b] - 1] = arr[i];
            count[b]--;
        }

        arr.swap(output);
    }
}

template<typename T>
void myRadixSort(std::vector<T>& vec, bool reverse = false) {
    if constexpr (std::is_same_v<T, uint32_t>) {
        radix_sort_uint32(vec); // сортировка для типа uint32_t
    } else if constexpr (std::is_same_v<T, bsoncxx::oid>) {
        radix_sort_oid(vec); // сортировка для oid mongo
    } else {
        throw std::invalid_argument("Такой тип не поддерживается сортировкой!");
    }

    if (reverse) {
        std::reverse(vec.begin(), vec.end());
    }
}