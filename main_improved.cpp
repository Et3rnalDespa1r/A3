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

class HyperLogLogStandard {
private:
    int b;
    int m;
    double alphaMM;
    std::vector<uint8_t> registers;
    HashFuncGen hasher;

public:
    HyperLogLogStandard(int b_bits, uint32_t seed) : b(b_bits), m(1 << b_bits), registers(m, 0), hasher(seed) {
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
        uint8_t rho = (w_shifted == 0) ? (32 - b + 1) : (__builtin_clz(w_shifted) + 1);
        if (rho > registers[j]) registers[j] = rho;
    }

    double estimate() const {
        double sum_inv = 0.0;
        int V = 0;
        for (int val : registers) {
            sum_inv += std::pow(2.0, -val);
            if (val == 0) V++;
        }
        double E = alphaMM * (1.0 / sum_inv);
        if (E <= 2.5 * m && V != 0) {
            E = m * std::log((double)m / V);
        }
        return E;
    }
    
    size_t memory_usage() const {
        return registers.size() * sizeof(uint8_t);
    }
};

class HyperLogLogCompact {
private:
    int b;
    int m;
    double alphaMM;
    std::vector<uint8_t> packed_registers;
    HashFuncGen hasher;

    uint8_t get_register(int index) const {
        int bit_start = index * 5;
        int byte_idx = bit_start / 8;
        int bit_offset = bit_start % 8;
        
        uint16_t raw = packed_registers[byte_idx];
        if (byte_idx + 1 < packed_registers.size()) {
            raw |= (uint16_t)packed_registers[byte_idx + 1] << 8;
        }
        
        return (raw >> bit_offset) & 0x1F;
    }

    void set_register(int index, uint8_t val) {
        int bit_start = index * 5;
        int byte_idx = bit_start / 8;
        int bit_offset = bit_start % 8;

        uint16_t mask = 0x1F;
        
        packed_registers[byte_idx] &= ~(mask << bit_offset);
        packed_registers[byte_idx] |= (val & mask) << bit_offset;

        if (bit_offset > 3) {
            packed_registers[byte_idx + 1] &= ~(mask >> (8 - bit_offset));
            packed_registers[byte_idx + 1] |= (val & mask) >> (8 - bit_offset);
        }
    }

public:
    HyperLogLogCompact(int b_bits, uint32_t seed) : b(b_bits), m(1 << b_bits), hasher(seed) {
        size_t bytes_needed = (m * 5 + 7) / 8;
        packed_registers.resize(bytes_needed, 0);
        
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
        uint8_t rho = (w_shifted == 0) ? (32 - b + 1) : (__builtin_clz(w_shifted) + 1);
        
        if (rho > 31) rho = 31;

        uint8_t current_val = get_register(j);
        if (rho > current_val) {
            set_register(j, rho);
        }
    }

    double estimate() const {
        double sum_inv = 0.0;
        int V = 0;
        for (int i = 0; i < m; ++i) {
            uint8_t val = get_register(i);
            sum_inv += std::pow(2.0, -val);
            if (val == 0) V++;
        }
        double E = alphaMM * (1.0 / sum_inv);
        if (E <= 2.5 * m && V != 0) {
            E = m * std::log((double)m / V);
        }
        return E;
    }
    
    size_t memory_usage() const {
        return packed_registers.size() * sizeof(uint8_t);
    }
};

int main() {
    const int NUM_EXPERIMENTS = 10;
    const int STREAM_SIZE = 100000;
    const int B_BITS = 12;
    const int STEP = 5000;

    std::cout << "Этап 4: Сравнение Standard vs Compact (B=" << B_BITS << ")\n";
    
    HyperLogLogStandard dummyStd(B_BITS, 0);
    HyperLogLogCompact dummyCompact(B_BITS, 0);
    std::cout << "Память Standard: " << dummyStd.memory_usage() << " байт\n";
    std::cout << "Память Compact:  " << dummyCompact.memory_usage() << " байт\n";
    std::cout << "Экономия: " << (1.0 - (double)dummyCompact.memory_usage()/dummyStd.memory_usage())*100 << "%\n\n";

    std::ofstream csv("hll_improved.csv");
    csv << "Step,TrueCount,Est_Standard,Est_Compact\n";

    std::map<int, double> sum_std, sum_compact, sum_true;

    for (int run = 0; run < NUM_EXPERIMENTS; ++run) {
        RandomStreamGen streamGen(42 + run);
        HyperLogLogStandard hllStd(B_BITS, 1337 + run);
        HyperLogLogCompact hllCmp(B_BITS, 1337 + run);
        std::set<std::string> exact;

        for (int i = 1; i <= STREAM_SIZE; ++i) {
            std::string s = streamGen.next();
            hllStd.add(s);
            hllCmp.add(s);
            exact.insert(s);

            if (i % STEP == 0) {
                sum_std[i] += hllStd.estimate();
                sum_compact[i] += hllCmp.estimate();
                sum_true[i] += exact.size();
            }
        }
        if ((run+1) % 2 == 0) std::cout << "Прогон " << (run+1) << " завершен.\n";
    }

    for (auto const& [step, val] : sum_std) {
        csv << step << "," 
            << sum_true[step] / NUM_EXPERIMENTS << ","
            << sum_std[step] / NUM_EXPERIMENTS << ","
            << sum_compact[step] / NUM_EXPERIMENTS << "\n";
    }
    
    csv.close();
    std::cout << "Данные сохранены в hll_improved.csv\n";
    return 0;
}