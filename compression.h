#pragma once
#include <vector>

std::vector<uint8_t> compressPostingList(const std::vector<uint32_t> &docs) {
    if (docs.empty()) return {};

    std::vector<uint32_t> deltas; // дельты
    deltas.push_back(docs[0]); // первый документ как есть
    // остальные как разности
    for (size_t i = 1; i < docs.size(); i++) {
        deltas.push_back(docs[i] - docs[i - 1]);
    }

    // варинтное кодирование
    std::vector<uint8_t> compressed;
    // записываем дельты
    for (uint32_t d : deltas) {
        while (d >= 128) {
            compressed.push_back((d & 0x7F) | 0x80); // устанавливаем старший бит
            d >>= 7; // сдвигаем на 7 бит
        }
        compressed.push_back(d & 0x7F); // последний байт без старшего бита
    }
    return compressed;
}


// декомпрессия списка документов
std::vector<uint32_t> decompressPostingList(const std::vector<uint8_t> &data) {
    std::vector<uint32_t> deltas;
    size_t i = 0;
    // читаем дельты
    while (i < data.size()) {
        uint32_t value = 0;
        uint32_t shift = 0;
        while (true) {
            uint8_t byte = data[i++];
            value |= (byte & 0x7F) << shift; // добавляем 7 бит
            if ((byte & 0x80) == 0) break; // если старший бит не установлен, выходим
            shift += 7; // сдвигаем на 7 бит
        }
        deltas.push_back(value);
    }

    std::vector<uint32_t> docs; // восстанавливаем оригинальные docIDs
    if (!deltas.empty()) {
        docs.push_back(deltas[0]); // первый документ как есть
        for (size_t j = 1; j < deltas.size(); j++) {
            docs.push_back(docs.back() + deltas[j]); // остальные как суммы с предыдущим
        }
    }
    return docs;
}

void mergeInto(std::vector<uint8_t>& data1, const std::vector<uint8_t>& data2) {
    if (data2.empty()) return;
    if (data1.empty()) {
        data1 = data2; // или data1.assign(data2.begin(), data2.end());
        return;
    }

    // 1. Считаем sum1 = последний doc_id в data1 (сумма всех дельт)
    uint32_t sum1 = 0;
    size_t i = 0;
    while (i < data1.size()) {
        uint32_t delta = 0;
        uint32_t shift = 0;
        while (true) {
            uint8_t byte = data1[i++];
            delta |= (static_cast<uint32_t>(byte & 0x7F)) << shift;
            if ((byte & 0x80) == 0) break;
            shift += 7;
        }
        sum1 += delta;
    }

    // 2. Парсим первую дельту из data2
    i = 0;
    uint32_t first_delta2 = 0;
    uint32_t shift = 0;
    size_t first_delta_bytes = 0;
    while (true) {
        uint8_t byte = data2[i++];
        ++first_delta_bytes;
        first_delta2 |= (static_cast<uint32_t>(byte & 0x7F)) << shift;
        if ((byte & 0x80) == 0) break;
        shift += 7;
    }

    // 3. Новая первая дельта
    uint32_t new_first_delta = first_delta2 - sum1;  // гарантированно > 0
    // Но: строго говоря, можно assert(new_first_delta > 0), если условие нарушено — баг.

    // 4. Кодируем new_first_delta напрямую в data1 (без временного вектора)
    // → можно сделать итеративно с push_back
    uint32_t d = new_first_delta;
    // Оптимизация: заранее резервируем место (1–5 байт + остаток data2)
    data1.reserve(data1.size() + 5 + (data2.size() - first_delta_bytes));

    // Кодируем по частям и пушим в data1
    while (d >= 128) {
        data1.push_back(static_cast<uint8_t>((d & 0x7F) | 0x80));
        d >>= 7;
    }
    data1.push_back(static_cast<uint8_t>(d & 0x7F));

    // 5. Дописываем остаток data2 (всё после первой закодированной дельты)
    if (first_delta_bytes < data2.size()) {
        data1.insert(data1.end(),
                     data2.begin() + first_delta_bytes,
                     data2.end());
    }
}