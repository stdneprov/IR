#pragma once
#include "unordered_map.h"
#include <string>
#include <fstream>
#include <vector>
#include "compression.h"

bool serializeInvertedIndex(
    MyUnorderedMap<std::string, std::vector<uint32_t>>& invIdx,
    const std::string& filename
) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) return false;

    uint64_t token_count = invIdx.size();
    file.write(reinterpret_cast<const char*>(&token_count), sizeof(token_count));

    for (auto it = invIdx.begin(); it != invIdx.end(); ++it) {
        const std::string& term = it->first;
        const std::vector<uint32_t>& docIds = it->second;

        uint64_t termLen = term.size();
        file.write(reinterpret_cast<const char*>(&termLen), sizeof(termLen));
        file.write(term.c_str(), termLen);

        std::vector<uint8_t> compressed = compressPostingList(docIds);
        uint64_t compSize = compressed.size();
        file.write(reinterpret_cast<const char*>(&compSize), sizeof(compSize));
        file.write(reinterpret_cast<const char*>(compressed.data()), compSize);
    }

    return file.good();
}

bool serializeCompressedInvertedIndex(
    MyUnorderedMap<std::string, std::vector<uint8_t>>& invIdx,
    const std::string& filename
) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) return false;

    uint64_t token_count = invIdx.size();
    file.write(reinterpret_cast<const char*>(&token_count), sizeof(token_count));

    for (auto it = invIdx.begin(); it != invIdx.end(); ++it) {
        const std::string& term = it->first;
        const std::vector<uint8_t>& docIds = it->second;

        uint64_t termLen = term.size();
        file.write(reinterpret_cast<const char*>(&termLen), sizeof(termLen));
        file.write(term.c_str(), termLen);

        uint64_t compSize = docIds.size();
        file.write(reinterpret_cast<const char*>(&compSize), sizeof(compSize));
        file.write(reinterpret_cast<const char*>(docIds.data()), compSize);
    }

    return file.good();
}

bool deserializeInvertedIndex(
    MyUnorderedMap<std::string, std::vector<uint32_t>>& invIdx,
    const std::string& filename
) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) return false;

    invIdx.clear();

    uint64_t token_count;
    if (!file.read(reinterpret_cast<char*>(&token_count), sizeof(token_count))) {
        return false;
    }

    for (uint64_t i = 0; i < token_count; ++i) {
        uint64_t term_len;
        if (!file.read(reinterpret_cast<char*>(&term_len), sizeof(term_len))) {
            return false;
        }

        std::string term(term_len, '\0');
        if (!file.read(&term[0], term_len)) {
            return false;
        }

        uint64_t comp_size;
        if (!file.read(reinterpret_cast<char*>(&comp_size), sizeof(comp_size))) {
            return false;
        }

        std::vector<uint8_t> compressed(comp_size);
        if (!file.read(reinterpret_cast<char*>(compressed.data()), comp_size)) {
            return false;
        }

        std::vector<uint32_t> doc_ids = decompressPostingList(compressed);
        invIdx[term] = std::move(doc_ids);
    }

    return file.good();
}

bool deserializeCompressedInvertedIndex(
    MyUnorderedMap<std::string, std::vector<uint8_t>>& invIdx,
    const std::string& filename
) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) return false;

    invIdx.clear();

    uint64_t token_count;
    if (!file.read(reinterpret_cast<char*>(&token_count), sizeof(token_count))) {
        return false;
    }

    for (uint64_t i = 0; i < token_count; ++i) {
        uint64_t term_len;
        if (!file.read(reinterpret_cast<char*>(&term_len), sizeof(term_len))) {
            return false;
        }

        std::string term(term_len, '\0');
        if (!file.read(&term[0], term_len)) {
            return false;
        }

        uint64_t comp_size;
        if (!file.read(reinterpret_cast<char*>(&comp_size), sizeof(comp_size))) {
            return false;
        }

        std::vector<uint8_t> compressed(comp_size);
        if (!file.read(reinterpret_cast<char*>(compressed.data()), comp_size)) {
            return false;
        }

        invIdx[term] = std::move(compressed);
    }

    return file.good();
}

bool serializeForwardIndex(
    MyUnorderedMap<bsoncxx::oid, Pair<std::string, std::string> > &fwdIdx,
    const std::string& filename
) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) return false;

    uint64_t doc_count = fwdIdx.size();
    file.write(reinterpret_cast<const char*>(&doc_count), sizeof(doc_count));

    for (auto it = fwdIdx.begin(); it != fwdIdx.end(); ++it) {
        const std::string id = it->first.to_string();
        const Pair<std::string, std::string>& info = it->second;
        size_t id_len = id.size();
        file.write(reinterpret_cast<const char*>(&id_len), sizeof(id_len));
        file.write(id.c_str(), id_len);
        
        size_t url_len = info.first.size();
        file.write(reinterpret_cast<const char*>(&url_len), sizeof(url_len));
        file.write(info.first.c_str(), url_len);
        
        size_t title_len = info.second.size();
        file.write(reinterpret_cast<const char*>(&title_len), sizeof(title_len));
        file.write(info.second.c_str(), title_len);
    }

    return file.good();
}

bool deserializeForwardIndex(
    MyUnorderedMap<bsoncxx::oid, Pair<std::string, std::string> >& fwdIdx,
    const std::string& filename
) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) return false;

    fwdIdx.clear();

    uint64_t doc_count;
    if (!file.read(reinterpret_cast<char*>(&doc_count), sizeof(doc_count))) {
        return false;
    }

    for (uint64_t i = 0; i < doc_count; ++i) {
        uint64_t id_len;
        if (!file.read(reinterpret_cast<char*>(&id_len), sizeof(id_len))) {
            return false;
        }

        std::string id_str(id_len, '\0');
        if (!file.read(&id_str[0], id_len)) {
            return false;
        }

        bsoncxx::oid id(id_str);

        uint64_t url_len;
        if (!file.read(reinterpret_cast<char*>(&url_len), sizeof(url_len))) {
            return false;
        }

        std::string url(url_len, '\0');
        if (!file.read(&url[0], url_len)) {
            return false;
        }

        uint64_t title_len;
        if (!file.read(reinterpret_cast<char*>(&title_len), sizeof(title_len))) {
            return false;
        }

        std::string title(title_len, '\0');
        if (!file.read(&title[0], title_len)) {
            return false;
        }

        fwdIdx[id] = Pair<std::string, std::string>(std::move(url), std::move(title));
    }

    return file.good();
}

bool serializeIdToOid(
    std::vector<bsoncxx::oid> &idToOid,
    const std::string& filename
) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) return false;

    uint64_t doc_count = idToOid.size();
    file.write(reinterpret_cast<const char*>(&doc_count), sizeof(doc_count));

    for (uint64_t i = 0; i < doc_count; ++i) {
        const std::string id = idToOid[i].to_string();
        size_t id_len = id.size();
        file.write(reinterpret_cast<const char*>(&id_len), sizeof(id_len));
        file.write(id.c_str(), id_len);
    }

    return file.good();
}

bool deserializeIdToOid(
    std::vector<bsoncxx::oid>& idToOid,
    const std::string& filename
) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) return false;

    idToOid.clear();

    uint64_t doc_count;
    if (!file.read(reinterpret_cast<char*>(&doc_count), sizeof(doc_count))) {
        return false;
    }

    idToOid.reserve(doc_count);

    for (uint64_t i = 0; i < doc_count; ++i) {
        uint64_t id_len;
        if (!file.read(reinterpret_cast<char*>(&id_len), sizeof(id_len))) {
            return false;
        }

        std::string id_str(id_len, '\0');
        if (!file.read(&id_str[0], id_len)) {
            return false;
        }

        idToOid.emplace_back(id_str);  // bsoncxx::oid конструируется из строки
    }

    return file.good();
}

bool serializeTermFrequency(
    std::vector<MyUnorderedMap<std::string, uint32_t> >& termFreq,
    const std::string& filename
) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) return false;

    uint32_t doc_count = static_cast<uint32_t>(termFreq.size());
    file.write(reinterpret_cast<const char*>(&doc_count), sizeof(doc_count));

    for (uint32_t doc_id = 0; doc_id < doc_count; ++doc_id) {
        auto& tf_map = termFreq[doc_id];

        uint32_t term_count = static_cast<uint32_t>(tf_map.size());
        file.write(reinterpret_cast<const char*>(&doc_id), sizeof(doc_id));
        file.write(reinterpret_cast<const char*>(&term_count), sizeof(term_count));

        for (auto it = tf_map.begin(); it != tf_map.end(); ++it) {
            const std::string& term = it->first;
            uint32_t freq = it->second;

            uint32_t term_len = static_cast<uint32_t>(term.size());
            file.write(reinterpret_cast<const char*>(&term_len), sizeof(term_len));
            file.write(term.c_str(), term_len);
            file.write(reinterpret_cast<const char*>(&freq), sizeof(freq));
        }
    }

    return file.good();
}

bool deserializeTermFrequency(
    std::vector<MyUnorderedMap<std::string, uint32_t> >& termFreq,
    const std::string& filename
) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) return false;

    termFreq.clear();

    uint32_t doc_count;
    if (!file.read(reinterpret_cast<char*>(&doc_count), sizeof(doc_count))) {
        return false;
    }

    termFreq.resize(doc_count);

    for (uint32_t doc_id = 0; doc_id < doc_count; ++doc_id) {
        uint32_t stored_doc_id, term_count;
        if (!file.read(reinterpret_cast<char*>(&stored_doc_id), sizeof(stored_doc_id)) ||
            !file.read(reinterpret_cast<char*>(&term_count), sizeof(term_count))) {
            return false;
        }

        auto& tf_map = termFreq[doc_id];

        for (uint32_t j = 0; j < term_count; ++j) {
            uint32_t term_len;
            if (!file.read(reinterpret_cast<char*>(&term_len), sizeof(term_len))) {
                return false;
            }

            std::string term(term_len, '\0');
            if (!file.read(&term[0], term_len)) {
                return false;
            }

            uint32_t freq;
            if (!file.read(reinterpret_cast<char*>(&freq), sizeof(freq))) {
                return false;
            }

            tf_map[term] = freq;
        }
    }

    return file.good();
}

bool serializeTermFrequencyTotal(
    MyUnorderedMap<std::string, uint32_t>& termFreqTotal,
    const std::string& filename
) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) return false;

    uint32_t term_count = static_cast<uint32_t>(termFreqTotal.size());
    file.write(reinterpret_cast<const char*>(&term_count), sizeof(term_count));

    for (auto it = termFreqTotal.begin(); it != termFreqTotal.end(); ++it) {
        const std::string& term = it->first;
        uint32_t freq = it->second;

        uint32_t term_len = static_cast<uint32_t>(term.size());
        file.write(reinterpret_cast<const char*>(&term_len), sizeof(term_len));
        file.write(term.c_str(), term_len);
        file.write(reinterpret_cast<const char*>(&freq), sizeof(freq));
    }

    return file.good();
}

bool deserializeTermFrequencyTotal(
    MyUnorderedMap<std::string, uint32_t>& termFreqTotal,
    const std::string& filename
) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) return false;

    termFreqTotal.clear();

    

    uint32_t stored_doc_id, term_count;
    if (!file.read(reinterpret_cast<char*>(&term_count), sizeof(term_count))) {
        return false;
    }

    for (uint32_t j = 0; j < term_count; ++j) {
        uint32_t term_len;
        if (!file.read(reinterpret_cast<char*>(&term_len), sizeof(term_len))) {
            return false;
        }

        std::string term(term_len, '\0');
        if (!file.read(&term[0], term_len)) {
            return false;
        }

        uint32_t freq;
        if (!file.read(reinterpret_cast<char*>(&freq), sizeof(freq))) {
            return false;
        }

        termFreqTotal[term] = freq;
    }

    return file.good();
}

bool saveIdxMeta(uint32_t batchSize, uint32_t documentQuantity, const std::string& filename) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) {
        return false;
    }

    file.write(reinterpret_cast<const char*>(&batchSize), sizeof(batchSize));
    file.write(reinterpret_cast<const char*>(&documentQuantity), sizeof(documentQuantity));

    return file.good();
}

bool loadIdxMeta(uint32_t& batchSize, uint32_t& documentQuantity, const std::string& filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
        return false;
    }

    file.read(reinterpret_cast<char*>(&batchSize), sizeof(batchSize));
    file.read(reinterpret_cast<char*>(&documentQuantity), sizeof(documentQuantity));

    return file.good() && file.gcount() == static_cast<std::streamsize>(sizeof(batchSize) + sizeof(documentQuantity));
}