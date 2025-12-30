#pragma once
#include <string>
#include <vector>
#include "unordered_map.h"
#include <fstream>
#include <cmath>

std::vector<std::string> tokenizeQuery(const std::string& query) {
    std::vector<std::string> tokens;
    std::string current;

    // разбор строки на токены
    for (size_t i = 0; i < query.size(); i++) {
        char c = query[i];

        if (c == '(' || c == ')' || c == '!') {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
            tokens.push_back(std::string(1, c));
        } else if (c == '&' && i + 1 < query.size() && query[i + 1] == '&') {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
            tokens.push_back("&&");
            i++;
        } else if (c == '|' && i + 1 < query.size() && query[i + 1] == '|') {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
            tokens.push_back("||");
            i++;
        } else if (isspace(static_cast<unsigned char>(c))) {
             if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
        } else {
            current += c;
        }
    }

    if (!current.empty()) {
        tokens.push_back(current);
    }

    return tokens; // возвращаем вектор токенов
}


// вставка неявных AND между терминами
std::vector<std::string> insertImplicitAnd(const std::vector<std::string>& tokens) {
    std::vector<std::string> result;
    for (size_t i = 0; i < tokens.size(); i++) {
        result.push_back(tokens[i]);

        if (i + 1 < tokens.size()) {
            const std::string& curr = tokens[i];
            const std::string& next = tokens[i + 1];
            bool currIsTerm = (curr != "&&" && curr != "||" && curr != "!" && curr != "(");
            bool nexIsTerm = (next != "&&" && next != "||" && next != ")"); // next != "!"
            if (currIsTerm && nexIsTerm) {
                result.push_back("&&"); // замена пробела на &&
            }
        }
    }
    return result;
}

// получение приоритета элемента
int getPriority(const std::string& op) {
    if (op == "||") return 1;
    if (op == "&&") return 2;
    if (op == "!") return 3;

    return 0;
}

std::vector<uint32_t> exclude(const std::vector<uint32_t>& b, uint32_t documentQuantity) {
    std::vector<uint32_t> result;
    result.reserve(documentQuantity - b.size());

    uint32_t doc_id = 0;
    size_t idx = 0;

    while (doc_id < documentQuantity) {
        if (idx >= b.size()) {
            result.push_back(doc_id);
            ++doc_id;
            continue;
        }

        if (doc_id < b[idx]) {
            result.push_back(doc_id);
            ++doc_id;
        } else if (doc_id == b[idx]) {
            ++doc_id;
            ++idx;
        } else {
            ++idx;
        }
    }

    return result;
}

std::vector<uint32_t> intersect(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
    std::vector<uint32_t> result;
    result.reserve(std::min(a.size(), b.size()));

    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i] < b[j]) {
            ++i;
        } else if (a[i] > b[j]) {
            ++j;
        } else {
            result.push_back(a[i]);
            ++i;
            ++j;
        }
    }

    return result;
}

std::vector<uint32_t> unite(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
    std::vector<uint32_t> result;
    result.reserve(a.size() + b.size());

    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i] < b[j]) {
            result.push_back(a[i]);
            ++i;
        } else if (a[i] > b[j]) {
            result.push_back(b[j]);
            ++j;
        } else { // a[i] == b[j]
            result.push_back(a[i]); // или b[j] — одно и то же
            ++i;
            ++j;
        }
    }

    while (i < a.size()) {
        result.push_back(a[i]);
        ++i;
    }
    while (j < b.size()) {
        result.push_back(b[j]);
        ++j;
    }

    return result;
}



inline double computeIDF(uint32_t df, uint32_t documentQuantity) {
    if (df == 0 || documentQuantity == 0) return 0.0;
    return std::log10(static_cast<double>(documentQuantity) / df);
}

inline double computeTF(uint32_t rawFreq) {
    if (rawFreq == 0) return 0.0;
    return 1.0 + std::log10(static_cast<double>(rawFreq));
}

std::vector<Pair<Pair<std::string, std::string>, double>> resolveNamesAndCalculateTFIDF(
    const std::vector<uint32_t>& docIds,
    const std::vector<std::string>& terms,
    MyUnorderedMap<std::string, uint32_t>& tcf,
    uint8_t batchSize, uint32_t documentQuantity
) {


    uint32_t batchId = 0u;
    bool batchLoaded = false;
    std::vector<MyUnorderedMap<std::string, uint32_t>> tdf;
    MyUnorderedMap<bsoncxx::oid, Pair<std::string, std::string>> fwdIdx;
    std::vector<bsoncxx::oid> idToOid;

    // Резервируем результат (но не инициализируем — используем emplace_back)
    std::vector<Pair<Pair<std::string, std::string>, double>> result;
    result.reserve(docIds.size());

    for (uint32_t i = 0; i < docIds.size(); ++i) {
        uint32_t globalId = docIds[i];
        uint32_t newBatchId = globalId / batchSize;

        if (newBatchId != batchId || !batchLoaded) {
            batchId = newBatchId;
            // Загружаем данные для нового батча
            std::string prefix = std::to_string(batchId) + "b_";
            deserializeTermFrequency(tdf, prefix + "tf.bin");
            deserializeForwardIndex(fwdIdx, prefix + "fwd.bin");
            deserializeIdToOid(idToOid, prefix + "oid.bin");
            batchLoaded = true;
        }

        uint32_t localId = globalId % batchSize;

        if (localId >= idToOid.size()) {
            result.emplace_back(Pair(Pair<std::string, std::string>("", ""), 0.0));
            continue;
        }

        bsoncxx::oid oid = idToOid[localId];
        auto itFwd = fwdIdx.find(oid);
        if (itFwd == fwdIdx.end()) {
            result.emplace_back(Pair(Pair<std::string, std::string>("", ""), 0.0));
            continue;
        }
        Pair<std::string, std::string> meta = itFwd->second;

        // === Расчёт TF-IDF ===
        double score = 0.0;

        for (const std::string& term : terms) {
            // 1. IDF: получаем df из tcf (uint8_t → uint32_t)
            auto itDf = tcf.find(term);
            uint32_t df = (itDf != tcf.end()) ? static_cast<uint32_t>(itDf->second) : 0;
            // ⚠️ Если real_df > 255, df = 255 → IDF занижен. Для частых терминов — ок.
            double idf = computeIDF(df, documentQuantity);

            // Если IDF = 0 (термин нигде не встречается), пропускаем
            if (idf == 0.0) {
                continue;
            }

            // 2. TF: из tdf[localId]
            if (localId < tdf.size()) {
                auto& docTfMap = tdf[localId];
                auto itTf = docTfMap.find(term);
                uint32_t tf_raw = (itTf != docTfMap.end()) ? itTf->second : 0;
                double tf = computeTF(tf_raw);
                score += tf * idf;
            }
        }

        result.emplace_back(Pair(meta, score));
    }


    return result;
}

std::vector<Pair<Pair<std::string, std::string>, double>> booleanSearch(const std::string& query, uint32_t batchSize, uint32_t documentQuantity, MyUnorderedMap<std::string, std::vector<uint8_t> > &invIdx, MyUnorderedMap<std::string, uint32_t>& termFreqTotal) {
    if (query.empty()) {
        return {};
    }

    if (query.find('&') == std::string::npos &&
        query.find('|') == std::string::npos &&
        query.find('!') == std::string::npos) 
    {
        auto tokens = tokenizeQuery(query);
        if (tokens.empty()) {
            return {};
        }

        // Нормализуем первый термин
        std::string term0 = porter_stem(tokens[0]);
        auto it0 = invIdx.find(term0);
        if (it0 == invIdx.end()) {
            return {}; // термин не найден
        }
        std::vector<uint32_t> result = decompressPostingList(it0->second);

        // Пересечение со всеми остальными термами
        for (size_t i = 1; i < tokens.size(); ++i) {
            std::string term = porter_stem(tokens[i]);
            auto it = invIdx.find(term);
            if (it == invIdx.end()) {
                return {};
            }
            result = intersect(result, decompressPostingList(it->second));
        }

        return resolveNamesAndCalculateTFIDF(result, tokens, termFreqTotal, batchSize, documentQuantity);
    }

    // === Булев поиск ===
    auto tokens = tokenizeQuery(query);
    if (tokens.empty()) {
        return {};
    }

    auto tokensAdv = insertImplicitAnd(tokens);

    // Преобразование в RPN
    std::vector<std::string> out;
    std::vector<std::string> ops;

    for (const auto& token : tokensAdv) {
        if (token == "(") {
            ops.push_back(token);
        } else if (token == ")") {
            while (!ops.empty() && ops.back() != "(") {
                out.push_back(ops.back());
                ops.pop_back();
            }
            if (!ops.empty()) {
                ops.pop_back(); // убрать '('
            }
        } else if (token == "!" || token == "&&" || token == "||") {
            while (!ops.empty() && 
                   ops.back() != "(" && 
                   getPriority(ops.back()) >= getPriority(token)) {
                out.push_back(ops.back());
                ops.pop_back();
            }
            ops.push_back(token);
        } else {
            out.push_back(token);
        }
    }
    while (!ops.empty()) {
        out.push_back(ops.back());
        ops.pop_back();
    }

    // Вычисление RPN
    std::vector<std::vector<uint8_t>> res;
    std::vector<std::string> terms;
    for (const auto& token : out) {
        if (token == "!") {
            if (res.empty()) {
                return {};
            }
            auto operand = decompressPostingList(res.back());
            res.pop_back();
            res.push_back(compressPostingList(exclude(operand, documentQuantity)));
        } else if (token == "&&") {
            if (res.size() < 2) {
                return {};
            }
            auto right = decompressPostingList(res.back()); res.pop_back();
            auto left = decompressPostingList(res.back()); res.pop_back();
            res.push_back(compressPostingList(intersect(left, right)));
        } else if (token == "||") {
            if (res.size() < 2) {
                return {};
            }
            auto right = decompressPostingList(res.back()); res.pop_back();
            auto left = decompressPostingList(res.back()); res.pop_back();
            res.push_back(compressPostingList(unite(left, right)));
        } else {
            std::string norm = porter_stem(token);
            auto it = invIdx.find(norm);
            terms.push_back(norm);
            if (it != invIdx.end()) {
                res.push_back(it->second);
            } else {
                res.push_back({});
            }
        }
    }

    if (res.empty()) {
        return {};
    }
    return resolveNamesAndCalculateTFIDF(decompressPostingList(res.back()), terms, termFreqTotal, batchSize, documentQuantity);
}