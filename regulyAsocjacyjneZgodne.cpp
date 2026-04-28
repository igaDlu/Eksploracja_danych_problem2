#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <map>
#include <set>
#include <algorithm>
#include <unordered_map>

using namespace std;

// Struktura reprezentująca regułę (odpowiednik słownika)
struct AssociationRule {
    vector<string> A; // LHS
    vector<string> B; // RHS
    double supp;
    double conf;
};

struct FPNode {
    string item;
    int count;
    FPNode* parent;
    map<string, FPNode*> children;
    FPNode* nodeLink;

    FPNode(string item, FPNode* parent) 
        : item(item), parent(parent), count(1), nodeLink(nullptr) {}
};

// --- GENEROWANIE REGUŁ ---
vector<AssociationRule> generateRules(const map<set<string>, int>& frequentItemsets, double minConf, bool verbose) {
    vector<AssociationRule> rules;
    
    if (verbose) cout << "\n--- GENEROWANIE REGUL ASOCJACYJNYCH ---\n";

    for (auto const& [itemset, support] : frequentItemsets) {
        if (itemset.size() < 2) continue;

        // Generowanie reguł dla każdego możliwego następnika (RHS) o rozmiarze 1
        for (const string& rhs_item : itemset) {
            set<string> lhs = itemset;
            lhs.erase(rhs_item);

            if (frequentItemsets.count(lhs)) {
                double conf = (double)support / frequentItemsets.at(lhs);
                if (conf >= minConf) {
                    AssociationRule rule;
                    rule.A = vector<string>(lhs.begin(), lhs.end());
                    rule.B = {rhs_item};
                    rule.supp = (double)support;
                    rule.conf = conf;
                    rules.push_back(rule);

                    if (verbose) {
                        cout << "{ ";
                        for (auto const& s : rule.A) cout << s << " ";
                        cout << "} => { " << rhs_item << " }, support = " << rule.supp 
                             << ", confidence = " << rule.conf << endl;
                    }
                }
            }
        }
    }
    return rules;
}

// Funkcje pomocnicze FP-Tree
void insertTree(const vector<string>& transaction, FPNode* root, map<string, FPNode*>& headerTable) {
    FPNode* curr = root;
    for (const string& item : transaction) {
        if (curr->children.find(item) != curr->children.end()) {
            curr->children[item]->count++;
        } else {
            FPNode* newNode = new FPNode(item, curr);
            curr->children[item] = newNode;
            if (headerTable[item] == nullptr) {
                headerTable[item] = newNode;
            } else {
                FPNode* temp = headerTable[item];
                while (temp->nodeLink != nullptr) temp = temp->nodeLink;
                temp->nodeLink = newNode;
            }
        }
        curr = curr->children[item];
    }
}

void mineTree(FPNode* root, map<string, FPNode*>& headerTable, int minSup, 
              set<string> prefix, map<set<string>, int>& frequentItemsets) {
    vector<pair<string, FPNode*>> items;
    for (auto const& [name, node] : headerTable) items.push_back({name, node});
    
    for (auto const& [itemName, headNode] : items) {
        set<string> newPrefix = prefix;
        newPrefix.insert(itemName);
        
        int support = 0;
        FPNode* curr = headNode;
        while (curr) {
            support += curr->count;
            curr = curr->nodeLink;
        }
        
        if (support >= minSup) {
            frequentItemsets[newPrefix] = support;

            map<vector<string>, int> conditionalPatterns;
            curr = headNode;
            while (curr) {
                vector<string> path;
                FPNode* p = curr->parent;
                while (p && p->item != "root") {
                    path.push_back(p->item);
                    p = p->parent;
                }
                if (!path.empty()) conditionalPatterns[path] = curr->count;
                curr = curr->nodeLink;
            }

            map<string, int> condFList;
            for (auto const& [path, count] : conditionalPatterns) {
                for (const string& it : path) condFList[it] += count;
            }

            FPNode* condRoot = new FPNode("root", nullptr);
            map<string, FPNode*> condHeaderTable;
            for (auto& [path, count] : conditionalPatterns) {
                vector<string> filteredPath;
                for (const string& it : path) {
                    if (condFList[it] >= minSup) filteredPath.push_back(it);
                }
                sort(filteredPath.begin(), filteredPath.end(), [&](const string& a, const string& b) {
                    return condFList[a] > condFList[b];
                });
                for(int i=0; i<count; ++i) insertTree(filteredPath, condRoot, condHeaderTable);
            }

            if (!condHeaderTable.empty()) {
                mineTree(condRoot, condHeaderTable, minSup, newPrefix, frequentItemsets);
            }
        }
    }
}

// Funkcja wczytująca CSV
vector<vector<string>> loadCSV(string path) {
    vector<vector<string>> transactions;
    ifstream file(path);
    string line;
    if (!file.is_open()) return transactions;
    unordered_map<string, set<string>> temp_groups;
    getline(file, line); 
    while (getline(file, line)) {
        stringstream ss(line);
        string cell, invoice, item;
        int i = 0;
        while (getline(ss, cell, ',')) {
            if (i == 0) invoice = cell;
            if (i == 2) item = cell;
            i++;
        }
        if (!invoice.empty() && !item.empty()) temp_groups[invoice].insert(item);
    }
    for (auto const& [id, items] : temp_groups) transactions.push_back(vector<string>(items.begin(), items.end()));
    return transactions;
}

int main(int argc, char* argv[]) {
    if (argc < 4) {
        cout << "Użycie: ./program <min_sup> <min_conf> <verbose (0 lub 1)>" << endl;
        return 1;
    }

    int minSup = stoi(argv[1]);
    double minConf = stod(argv[2]);
    bool verbose = (string(argv[3]) == "1" || string(argv[3]) == "true");

    string path = "online_retail_II.csv";

    if (verbose) cout << "Wczytywanie danych..." << endl;
    vector<vector<string>> transactions = loadCSV(path);
    if (verbose) cout << "Przetworzono " << transactions.size() << " transakcji." << endl;

    // Przetwarzanie F-List i budowa drzewa
    map<string, int> f_list;
    for (auto const& trans : transactions) {
        for (auto const& item : trans) f_list[item]++;
    }

    map<string, int> filtered_f_list;
    for (auto const& [item, count] : f_list) {
        if (count >= minSup) filtered_f_list[item] = count;
    }

    for (auto& trans : transactions) {
        trans.erase(remove_if(trans.begin(), trans.end(), [&](const string& i) {
            return filtered_f_list.find(i) == filtered_f_list.end();
        }), trans.end());
        sort(trans.begin(), trans.end(), [&](const string& a, const string& b) {
            if (filtered_f_list[a] != filtered_f_list[b]) return filtered_f_list[a] > filtered_f_list[b];
            return a < b;
        });
    }

    FPNode* root = new FPNode("root", nullptr);
    map<string, FPNode*> headerTable;
    for (const auto& it : filtered_f_list) headerTable[it.first] = nullptr;
    for (const auto& trans : transactions) if (!trans.empty()) insertTree(trans, root, headerTable);

    map<set<string>, int> frequentItemsets;
    if (verbose) cout << "Rozpoczynanie miningu FP-Tree..." << endl;
    mineTree(root, headerTable, minSup, {}, frequentItemsets);
    
    vector<AssociationRule> finalRules = generateRules(frequentItemsets, minConf, verbose);

    if (verbose) cout << "Znaleziono " << finalRules.size() << " regul." << endl;

    return 0;
}