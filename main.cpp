#include <cassert>
#include <iostream>
#include "stemming.h"
#include "tokenisation.h"
#include "unordered_map.h"
#include <vector>
#include <bsoncxx/builder/basic/document.hpp>
#include <bsoncxx/json.hpp>
#include <mongocxx/client.hpp>
#include <mongocxx/instance.hpp>
#include <mongocxx/uri.hpp>
#include "compression.h"
#include "serialize.h"
#include <filesystem>
#include <stdexcept>
#include <string>
#include <fstream>
#include "boolean_query.h"

namespace fs = std::filesystem;


void proccessDocumentContent(const std::string &text, uint32_t globalId, uint32_t id, MyUnorderedMap<std::string, std::vector<uint32_t> > &invIdx, std::vector<MyUnorderedMap<std::string, uint32_t> > &termFreq, MyUnorderedMap<std::string, uint32_t> &termFreqTotal) {
    std::vector<std::string> tokens = tokenize(text);


    for (int i = 0; i < tokens.size(); ++i) {
        std::string term = porter_stem(tokens[i]);

        uint32_t &fr = termFreq[id][term];
        ++termFreqTotal[term];
        if (++fr == 1u) {
            invIdx[term].push_back(globalId);
        }
    }
}

std::string getOptionalString(const bsoncxx::document::view& doc, const char* key) {
    auto elem = doc[key];
    if (elem && elem.type() == bsoncxx::type::k_string) {
        return std::string(elem.get_string().value);
    }
    return "";
}

void proccessBatch(mongocxx::cursor& cursor,
    uint32_t batchNumber,
    uint32_t batchSize,
    MyUnorderedMap<std::string, std::vector<uint32_t> > &invIdx,
    std::vector<bsoncxx::oid> &idToOid,
    MyUnorderedMap<bsoncxx::oid, Pair<std::string, std::string> > &fwdIdx,
    std::vector<MyUnorderedMap<std::string, uint32_t> > &termFreq,
    MyUnorderedMap<std::string, uint32_t> &termFreqTotal
) {
    uint32_t docIdStart = batchNumber * batchSize;
    uint32_t docId = 0u;
    
    for (auto&& doc : cursor) {
        uint32_t globalId = docId + docIdStart;
        if (globalId % 500 == 0) {
            std::cout << "  Processing document " << (docId + docIdStart) << "...\n";
            std::cout.flush();
        }

        bsoncxx::oid id = doc["_id"].get_oid().value;
        std::string url = getOptionalString(doc, "url");
        std::string title = getOptionalString(doc, "title");
        std::string rawHtml = getOptionalString(doc, "raw_html");
        idToOid[docId] = id;

        fwdIdx[id] = {url, title};
        
        proccessDocumentContent(rawHtml, globalId, docId, invIdx, termFreq, termFreqTotal);
        rawHtml.clear();
        rawHtml.shrink_to_fit();

        docId++;
    }
}

bool mergeIndexPair(
    MyUnorderedMap<std::string, std::vector<uint8_t>>& invIdx,
    const std::string& filename
) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) return false;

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

        auto it = invIdx.find(term);
        if (it == invIdx.end()) {
            invIdx[term] = std::move(compressed);
            continue;
        } else {
            mergeInto(invIdx[term], compressed);
        }
    }

    return file.good();
}

void mergeIndexes(uint32_t batchSize, uint32_t batchQuantity, MyUnorderedMap<std::string, std::vector<uint8_t> > &invIdx) {
    uint32_t level = 0u;
    std::string invIdxBaseTmplt = "L_inv.bin";
    
    while (batchQuantity > 1) {
        std::string levelStr = "_" + std::to_string(level) + invIdxBaseTmplt;
        std::string nextLevelStr = "_" + std::to_string(level + 1) + invIdxBaseTmplt;
        for (uint32_t i = 0u; i < batchQuantity / 2; ++i) {
            std::string cfn = std::to_string(i * 2) + levelStr;
            std::string nfn = std::to_string(i * 2 + 1) + levelStr;
            std::string nn = std::to_string(i) + nextLevelStr;
            deserializeCompressedInvertedIndex(invIdx, cfn);
            mergeIndexPair(invIdx, nfn);
            serializeCompressedInvertedIndex(invIdx, nn);
            if (fs::exists(cfn)) {
                fs::remove(cfn);
            }

            if (fs::exists(nfn)) {
                fs::remove(nfn);
            }
            invIdx.clear();
        }

        
        if (batchQuantity % 2 != 0) {
            std::string oldname = std::to_string(batchQuantity - 1) + levelStr;
            std::string newname = std::to_string((batchQuantity - 1) / 2) + nextLevelStr;
            fs::rename(oldname, newname);
        }

        batchQuantity = batchQuantity / 2 + (batchQuantity % 2);
        level++;

    }

    std::string levelStr = "0_" + std::to_string(level) + invIdxBaseTmplt;
    fs::rename(levelStr, "inv.bin");

}

uint32_t proccessCorpus(uint32_t batchSize, const std::string &db_url) {
    mongocxx::instance instance;
    mongocxx::uri uri(db_url);
    mongocxx::client client(uri);
    auto collection = client["robotdb"]["docs"];

    int64_t total_docs = collection.count_documents({});
    std::cout << "Total documents in DB: " << total_docs << "\n";
    MyUnorderedMap<std::string, std::vector<uint32_t> > invIdx;
    std::vector<bsoncxx::oid> idToOid(batchSize);
    idToOid.shrink_to_fit();
    MyUnorderedMap<bsoncxx::oid, Pair<std::string, std::string> > fwdIdx;
    std::vector<MyUnorderedMap<std::string, uint32_t> > termFreq(batchSize);
    termFreq.shrink_to_fit();
    uint32_t batchQuantity = total_docs / batchSize + (total_docs % batchSize == 0 ? 0 : 1);
    std::string invIdxTmplt = "_0L_inv.bin";
    std::string fwdIdxTmplt = "b_fwd.bin";
    std::string oidTmplt = "b_oid.bin";
    std::string tfTmplt = "b_tf.bin";
    MyUnorderedMap<std::string, uint32_t> termFreqTotal;
    for (uint32_t batchNumber = 0u; batchNumber < batchQuantity; ++batchNumber) {
        std::cout << "Proccess batch " << batchNumber << "\n";
        
        auto opts = mongocxx::options::find{};
        opts.skip(batchNumber * batchSize);
        opts.limit(batchSize);
        auto cursor = collection.find({}, opts);
        proccessBatch(cursor, batchNumber, batchSize, invIdx, idToOid, fwdIdx, termFreq, termFreqTotal);
        std::string batchNumberStr = std::to_string(batchNumber);
        std::string invIdxFn = batchNumberStr + invIdxTmplt;
        std::string fwdIdxFn = batchNumberStr + fwdIdxTmplt;
        std::string oidFn = batchNumberStr + oidTmplt;
        std::string tfFn = batchNumberStr + tfTmplt;
        serializeInvertedIndex(invIdx, invIdxFn);
        serializeForwardIndex(fwdIdx, fwdIdxFn);
        serializeIdToOid(idToOid, oidFn);
        serializeTermFrequency(termFreq, tfFn);
        
        invIdx.clear();
        for (auto& m : termFreq) {
            m.clear();
        }
        fwdIdx.clear();
    }

    serializeTermFrequencyTotal(termFreqTotal, "ttf.bin");

    return total_docs;
}

void buildIdx(const std::string &db_url) {
    uint32_t batchSize = 3000u;
    uint32_t documentQuantity = proccessCorpus(batchSize, db_url);
    uint32_t batchQuantity = documentQuantity / batchSize + (documentQuantity % batchSize == 0 ? 0 : 1);
    MyUnorderedMap<std::string, std::vector<uint8_t> > invIdx;
    mergeIndexes(batchSize, batchQuantity, invIdx);
    saveIdxMeta(batchSize, batchQuantity, "meta.bin");
}

bool loadIdx(uint32_t &batchSize, uint32_t &documentQuantity, MyUnorderedMap<std::string, std::vector<uint8_t> > &invIdx,
    MyUnorderedMap<std::string, uint32_t> &termFreqTotal) {

    if (!loadIdxMeta(batchSize, documentQuantity, "meta.bin")) {
        return false;
    }
    if (!deserializeCompressedInvertedIndex(invIdx, "inv.bin")) {
        return false;
    }
    if (!deserializeTermFrequencyTotal(termFreqTotal, "ttf.bin")) {
        return false;
    }
    return true;
}

void processQuerry(uint32_t &batchSize, uint32_t &documentQuantity, MyUnorderedMap<std::string, std::vector<uint8_t> > &invIdx,
    MyUnorderedMap<std::string, uint32_t> &termFreqTotal, const std::string &query) {

    
    std::vector<Pair<Pair<std::string, std::string>, double>> results = booleanSearch(query, batchSize, documentQuantity, invIdx, termFreqTotal);
    for (uint32_t i = 0u; i < results.size(); ++i) {
        std::cout << "Url: " << results[i].first.first << " title: " << results[i].first.second << " TF-IDF: " << results[i].second << "\n";
    }
}

int main() {
    MyUnorderedMap<std::string, std::vector<uint8_t> > invIdx;
    MyUnorderedMap<std::string, uint32_t> termFreqTotal;
    uint32_t batchSize, documentQuantity;
    if (!loadIdx(batchSize, documentQuantity, invIdx, termFreqTotal)) {
        buildIdx("mongodb://admin:password@localhost:27017/robotdb?authSource=admin");
    }

    loadIdx(batchSize, documentQuantity, invIdx, termFreqTotal);
    std::string query;
    std::cout << "\nsearch> ";
    while (std::getline(std::cin, query)) {
        processQuerry(batchSize, documentQuantity, invIdx, termFreqTotal, query);
        std::cout << "\nsearch> ";
    }


    return 0;
}