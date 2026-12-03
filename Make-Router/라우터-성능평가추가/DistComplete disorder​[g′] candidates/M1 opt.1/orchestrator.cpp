#define _CRT_SECURE_NO_WARNINGS
#include <iostream>
#include <vector>
#include "QCompiler.h"

#include <fstream>
#include <string>
#include <cstdio>
#include "json.hpp"

using namespace std;
using json = nlohmann::json;

void parser(int& num_lq, int& num_pq, vector<pair<int, int>>& qc, vector<pair<int, int>>& edge) {
    qc.clear(); edge.clear();
    num_lq = 0; num_pq = 0;

    std::ifstream f("devices/default_tokyo.json");
    if (!f) { cerr << "JSON 파일 열기 실패!\n"; return; }
    json j;
    f >> j;

    num_pq = j["count_physical_qubit"];
    for (auto& e : j["list_qubit_edge"]) {
        edge.push_back({ (int)e[0], (int)e[1] });
    }

    std::ifstream file("benchmarks/sym9_193.qasm");
    if (!file) { cerr << "QASM 파일 열기 실패!\n"; return; }
    std::string line;
    while (std::getline(file, line)) {
        int q1, q2; char end_char;
        if (std::sscanf(line.c_str(), " cx q[%d] , q[%d] %c", &q1, &q2, &end_char) == 3 && end_char == ';') {
            qc.push_back({ q1, q2 });
            num_lq = std::max(num_lq, std::max(q1, q2) + 1);
        }
    }
}

int main() {
    // 1. 테스트 회로 게이트
    // 2. 5큐비트 T자형 칩 커플링 간선
    int num_lq, num_pq;
    vector<pair<int, int>> qc, edge;

    parser(num_lq, num_pq, qc, edge);
    cout << num_lq << " " << num_pq << endl;

    // 3. 컴파일러 객체 생성 (4 논리 큐비트, 5 물리 노드)
    QCompiler qc1(num_lq, num_pq, qc, edge);

    // 4. 라우팅 실행
    vector<int> layout;
    qc1.mapping(layout);
    vector<pair<int, int>> routing_list;
    qc1.routing(routing_list);
    cout << "SWAP OVERHEAD: " << (routing_list.size() - qc.size())/ 3 << endl;

    return 0;
}
