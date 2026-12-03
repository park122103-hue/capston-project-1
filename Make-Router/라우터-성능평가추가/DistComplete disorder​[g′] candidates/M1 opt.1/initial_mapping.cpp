// ============================================================================
// File        : initial_mapping.cpp
// Version     : ver.2
// Updated     : 2026-12-03
// Author/Agent: 이현승 / GCP Vertex AI Team (scenario-b-opt1-impl-20261203)
// Prev Backup : _archive/ver.1/initial_mapping.cpp
// Summary     : getCost에 M1 평균거리(d_m1) 보간 및 Opt1(정책 A) 적용,
//               getBestP 부동소수점 센티넬·동률 drift 방지 강화 (QCompiler.h 무수정)
// ============================================================================

/*
* initial_mapper.cpp
* initial_mapper.cpp
* initial_mapper.cpp
* 원래 AQubits_log.cpp 였던 코드를 약간 수정해서 재활용한 버전이다.
* 당연하게도 매핑을 위한 모든 함수와 매핑 함수가 있는 코드이다.
*/

#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>
#include "QCompiler.h"

using namespace std;

double QCompiler::getAffinity(int q_cand) const {
	double power = 1.0;
	double affinity = 0.0;

	for (int t = 0; t < T; t++) {
		if (grid[q_cand][t] == -1) {
			power *= param_alpha;
			continue;
		}
		int gate_id = grid[q_cand][t];
		int q_other = (q_cand != qc[gate_id].first) ? qc[gate_id].first : qc[gate_id].second;
		if (l2p[q_other] != -1) {  // 
			affinity += power;
		}
		power *= param_alpha;
	}
	return affinity;
}

double QCompiler::getCost(int best_q, int Q_cand) const {
	// ver.2 (M1): 기배치 물리 노드 집합 M_P에 대한 평균 거리 d_m1 사전 계산
	// (int64_t 누적으로 오버플로 방지, v != Q_cand 및 |M_P| == 0 0나눗셈 방어)
	std::int64_t sum_d = 0;
	int count_placed = 0;
	for (int v = 0; v < num_pq; v++) {
		if (p2l[v] != -1 && v != Q_cand) {
			sum_d += dist[Q_cand][v];
			count_placed++;
		}
	}
	const double d_m1 = (count_placed > 0)
		? (static_cast<double>(sum_d) / static_cast<double>(count_placed))
		: 1.0;

	double power = 1.0;
	double cost = 0.0;
	// Place best_q onto Q_cand
	for (int t = 0; t < T; t++) {
		if (grid[best_q][t] == -1) {
			power *= param_alpha;
			continue;
		}
		int gate_id = grid[best_q][t];
		int q_other = (best_q != qc[gate_id].first) ? qc[gate_id].first : qc[gate_id].second;
		int Q_other = l2p[q_other];
		if (Q_other != -1) {  // 기배치 상대: M1 감쇠 보간 비용 (직접 거리 항 + 평균 거리 배경 항)
			cost += power * (static_cast<double>(dist[Q_cand][Q_other]) - 1.0)
				+ (1.0 - power) * (d_m1 - 1.0);
		}
		// Q_other == -1 (미배치 상대): Opt1 (정책 A) — 스킵 (cost += 0.0)
		// 11,856회 벤치마크 실측 결과 Opt1이 Opt2/Opt3 대비 단독 1위
		power *= param_alpha;
	}
	return cost;
}

// ***** 큐비트 뽑기 기준에 따라 뽑기 *****
// 아직 짝지어지지 않은 논리 큐비트들 중 하나를 뽑는다. --> A(a)가 가장 큰 a를 뽑는다.
int QCompiler::getBestQ() const {
	int best_q = -1;
	double maxaff = -1;
	for (int q_cand = 0; q_cand < num_lq; q_cand++) {
		if (l2p[q_cand] != -1) continue;
		double aff = getAffinity(q_cand);
		if (best_q == -1 || aff > maxaff) {
			best_q = q_cand;
			maxaff = aff;
		}
		else if (aff == maxaff && importance[q_cand] > importance[best_q]) {
			best_q = q_cand;
			maxaff = aff;
		}
	}
	return best_q;
}
// 아직 짝지어지지 않은 물리 큐비트들 중 하나를 뽑는다. --> C(x)가 가장 작은 x를 뽑는다. 
int QCompiler::getBestP(int best_lq) {
	int best_Q = -1;
	// ver.2: 음수 센티넬(-1) 제거 및 부동소수점 동률 비교 임계값 도입
	double min_cost = std::numeric_limits<double>::infinity();
	constexpr double kEps = 1e-12;
	for (int Q_cand = 0; Q_cand < num_pq; Q_cand++) {
		if (p2l[Q_cand] != -1) continue;
		double cost = getCost(best_lq, Q_cand);
		if (best_Q == -1 || cost < min_cost - kEps) {
			best_Q = Q_cand;
			min_cost = cost;
		}
		else if (std::fabs(cost - min_cost) <= kEps && centrality[Q_cand] < centrality[best_Q]) {
			// 동률 시 min_cost 미갱신으로 epsilon-chain drift 원천 차단
			best_Q = Q_cand;
		}
	}
	return best_Q;
}

// ***** 특수 케이스 *****
// importance(lq)
int QCompiler::getFirstQ() const {
	int first_q = -1;
	double max_imp = -1;
	for (int q_cand = 0; q_cand < num_lq; q_cand++) {
		if (importance[q_cand] > max_imp) {
			max_imp = importance[q_cand];
			first_q = q_cand;
		}
	}
	return first_q;
}
// centrality()
int QCompiler::getFirstP() const {
	int first_Q = -1;
	int min_center = -1;
	for (int Q_cand = 0; Q_cand < num_pq; Q_cand++) {
		if (min_center == -1 || centrality[Q_cand] < min_center) {
			min_center = centrality[Q_cand];
			first_Q = Q_cand;
		}
	}
	return first_Q;
}

// ***** 본체 *****
// ***** 뽑은 Q와 P를 짝지은 후 저장, 반복 ***** 
void QCompiler::mapping(std::vector<int>& layout) {
	p2l.assign(num_pq, -1);
	l2p.assign(num_lq, -1);
	int first_lq = getFirstQ();
	int first_pq = getFirstP();
	doPlace(first_lq, first_pq);
	for (int i = 1; i < num_lq; i++) {
		int best_lq = getBestQ();
		// 논리 큐비트 고르기 실패에요
		if (best_lq == -1) {
			break;
		}
		int best_pq = getBestP(best_lq);
		if (best_pq == -1) {
			// 물리 큐비트 고르기 실패에요
			break;
		}
		doPlace(best_lq, best_pq);
	}
	layout = l2p;
}

inline void QCompiler::doPlace(int best_lq, int best_pq) {
	p2l[best_pq] = best_lq;
	l2p[best_lq] = best_pq;
}
