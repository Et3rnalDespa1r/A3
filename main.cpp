#include <iostream>
#include <vector>
#include <string>
#include <random>
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <set>
#include <map>
#include <fstream>
#include <iomanip>

class HashFuncGen {
private:
    uint32_t seed;
    static inline uint32_t rotl32(uint32_t x, int8_t r) {
        return (x << r) | (x >> (32 - r));
    }
public:
    HashFuncGen(uint32_t seed_val = 0) : seed(seed_val) {}
    uint32_t hash(const std::string& key) const {
        const int len = (int)key.length();
        const uint8_t* data = (const uint8_t*)key.data();
        const int nblocks = len / 4;
        uint32_t h1 = seed;
        const uint32_t c1 = 0xcc9e2d51;
        const uint32_t c2 = 0x1b873593;
        const uint32_t* blocks = (const uint32_t*)(data + nblocks * 4);
        for (int i = -nblocks; i; i++) {
            uint32_t k1 = blocks[i];
            k1 *= c1; k1 = rotl32(k1, 15); k1 *= c2;
            h1 ^= k1; h1 = rotl32(h1, 13); h1 = h1 * 5 + 0xe6546b64;
        }
        const uint8_t* tail = (const uint8_t*)(data + nblocks * 4);
        uint32_t k1 = 0;
        switch (len & 3) {
        case 3: k1 ^= tail[2] << 16;
        case 2: k1 ^= tail[1] << 8;
        case 1: k1 ^= tail[0];
                k1 *= c1; k1 = rotl32(k1, 15); k1 *= c2; h1 ^= k1;
        };
        h1 ^= len; h1 ^= h1 >> 16; h1 *= 0x85ebca6b; h1 ^= h1 >> 13; h1 *= 0xc2b2ae35; h1 ^= h1 >> 16;
        return h1;
    }
};

class RandomStreamGen {
private:
    std::mt19937 rng;
    std::uniform_int_distribution<int> length_dist;
    std::uniform_int_distribution<int> char_dist;
    const std::string chars = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
public:
    RandomStreamGen(unsigned int seed) : rng(seed), length_dist(1, 30), char_dist(0, 62) {}
    std::string next() {
        int length = length_dist(rng);
        std::string s; s.reserve(length);
        for (int i = 0; i < length; ++i) s += chars[char_dist(rng)];
        return s;
    }
};

class HyperLogLog {
private:
    int b;
    int m;
    double alphaMM;
    std::vector<uint8_t> registers;
    HashFuncGen hasher;

    uint8_t get_rho(uint32_t w) {
        if (w == 0) return 32 - b + 1;
        return __builtin_clz(w << b) + 1;
    }

public:
    HyperLogLog(int b_bits, uint32_t seed) : b(b_bits), m(1 << b_bits), registers(m, 0), hasher(seed) {
        double alpha;
        switch (m) {
            case 16: alpha = 0.673; break;
            case 32: alpha = 0.697; break;
            case 64: alpha = 0.709; break;
            default: alpha = 0.7213 / (1.0 + 1.079 / m);
        }
        alphaMM = alpha * m * m;
    }

    void add(const std::string& s) {
        uint32_t x = hasher.hash(s);
        uint32_t j = x >> (32 - b);
        uint32_t w_shifted = x << b;
        uint8_t rho = 0;
        if (w_shifted == 0) rho = (32 - b) + 1;
        else rho = __builtin_clz(w_shifted) + 1;

        if (rho > registers[j]) {
            registers[j] = rho;
        }
    }

    double count() const {
        double sum_inv = 0.0;
        for (int val : registers) {
            sum_inv += std::pow(2.0, -val);
        }
        double E = alphaMM * (1.0 / sum_inv);

        if (E <= 2.5 * m) {
            int V = 0;
            for (int val : registers) {
                if (val == 0) V++;
            }
            if (V != 0) {
                E = m * std::log((double)m / V);
            }
        }
        return E;
    }
};

int main() {
    const int NUM_EXPERIMENTS = 20;
    const int STREAM_SIZE = 100000;
    const int B_BITS = 12;
    const int STEP = 5000;

    std::cout << "Запуск симуляции HyperLogLog с B=" << B_BITS << " (" << (1<<B_BITS) << " регистров)..." << std::endl;

    std::map<int, std::vector<double>> stat_estimates;
    std::map<int, std::vector<double>> stat_exacts;

    for (int run = 0; run < NUM_EXPERIMENTS; ++run) {
        RandomStreamGen streamGen(42 + run);
        HyperLogLog hll(B_BITS, 1337 + run);
        std::set<std::string> exact_counter;

        for (int i = 1; i <= STREAM_SIZE; ++i) {
            std::string s = streamGen.next();
            hll.add(s);
            exact_counter.insert(s);

            if (i % STEP == 0) {
                stat_estimates[i].push_back(hll.count());
                stat_exacts[i].push_back((double)exact_counter.size());
            }
        }
        if ((run + 1) % 5 == 0) std::cout << "Прогон " << (run + 1) << " завершен." << std::endl;
    }

    std::ofstream csv("hll_data.csv");
    csv << "Step,TrueCount_Mean,Est_Mean,Est_StdDev,SingleRun_True,SingleRun_Est\n";

    for (auto const& [step, estimates] : stat_estimates) {
        double sum_est = 0, sq_sum_est = 0;
        for (double v : estimates) sum_est += v;
        double mean_est = sum_est / NUM_EXPERIMENTS;
        for (double v : estimates) sq_sum_est += (v - mean_est) * (v - mean_est);
        double stddev_est = std::sqrt(sq_sum_est / NUM_EXPERIMENTS);

        double sum_ex = 0;
        for (double v : stat_exacts[step]) sum_ex += v;
        double mean_ex = sum_ex / NUM_EXPERIMENTS;

        double single_true = stat_exacts[step][0];
        double single_est = stat_estimates[step][0];

        csv << step << "," << mean_ex << "," << mean_est << "," << stddev_est << ","
            << single_true << "," << single_est << "\n";
    }

    csv.close();
    std::cout << "Данные сохранены в файл \"hll_data.csv\". Используйте Python для построения графиков." << std::endl;

    return 0;
}