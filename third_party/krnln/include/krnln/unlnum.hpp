#ifndef KRNLN_BIG_NUM_HPP
#define KRNLN_BIG_NUM_HPP

#include <cstdint>
#include <vector>
#include <string>
#include <algorithm>
#include <stdexcept>
#include <cstring>
#include <iostream>
#include <sstream>

namespace krnln {

    constexpr uint32_t BIG_NUM_LOCAL_SIZE = 4;

    class unlnum {
    public:
        unlnum() : exp_(0), negative_(false), is_local_(true), local_size_(1) {
            local_[0] = 0;
        }

        explicit unlnum(const std::string& str) { *this = fromString(str); }
        explicit unlnum(uint64_t val);
        explicit unlnum(int64_t val);
        explicit unlnum(double val);

        unlnum(const unlnum& other) { copy_from(other); }
        unlnum(unlnum&& other) noexcept { move_from(std::move(other)); }
        unlnum& operator=(const unlnum& other) {
            if (this != &other) copy_from(other);
            return *this;
        }
        unlnum& operator=(unlnum&& other) noexcept {
            if (this != &other) move_from(std::move(other));
            return *this;
        }
        ~unlnum() { free_heap(); }

        static unlnum fromString(const std::string& str);
        std::string to_string() const;

        bool isZero() const;
        bool isNegative() const { return negative_; }
        bool hasFraction() const { return exp_ < 0; }
        int32_t sign() const;
        int64_t exponent() const { return exp_; }
        double toDouble() const;
        uint64_t toUint64() const;

        int compare(const unlnum& other) const;
        bool operator==(const unlnum& other) const { return compare(other) == 0; }
        bool operator!=(const unlnum& other) const { return compare(other) != 0; }
        bool operator< (const unlnum& other) const { return compare(other) < 0; }
        bool operator<=(const unlnum& other) const { return compare(other) <= 0; }
        bool operator> (const unlnum& other) const { return compare(other) > 0; }
        bool operator>=(const unlnum& other) const { return compare(other) >= 0; }

        unlnum abs() const;
        unlnum operator-() const;

        unlnum operator+(const unlnum& other) const;
        unlnum operator-(const unlnum& other) const { return *this + (-other); }
        unlnum operator*(const unlnum& other) const;
        unlnum operator/(const unlnum& other) const;

        unlnum& operator+=(const unlnum& other);
        unlnum& operator-=(const unlnum& other) { return *this += (-other); }
        unlnum& operator*=(const unlnum& other);
        unlnum& operator/=(const unlnum& other) { *this = *this / other; return *this; }

        unlnum& mul_pow10(uint64_t k);

    private:
        int64_t exp_;
        bool negative_;

        bool is_local_;
        union {
            uint32_t local_[BIG_NUM_LOCAL_SIZE];
            struct {
                uint32_t* heap_;
                uint32_t size_;
                uint32_t capacity_;
            };
        };
        uint32_t local_size_;

        void free_heap();
        void copy_from(const unlnum& other);
        void move_from(unlnum&& other);
        uint32_t* data() { return is_local_ ? local_ : heap_; }
        const uint32_t* data() const { return is_local_ ? local_ : heap_; }
        uint32_t size() const { return is_local_ ? local_size_ : size_; }
        void set_size(uint32_t n);
        void reserve(uint32_t n);
        void normalize();

        static void add_internal(const uint32_t* a, uint32_t a_len,
            const uint32_t* b, uint32_t b_len,
            std::vector<uint32_t>& result);
        static void sub_internal(const uint32_t* a, uint32_t a_len,
            const uint32_t* b, uint32_t b_len,
            std::vector<uint32_t>& result);
        static void mul_internal(const uint32_t* a, uint32_t a_len,
            const uint32_t* b, uint32_t b_len,
            std::vector<uint32_t>& result);

        // 绝对值减法，要求 *this >= other >= 0
        unlnum sub_abs(const unlnum& other) const;

        // 快速计算 10^k
        static unlnum pow10(uint64_t k);

        // 用于除法的辅助函数（十进制字符串操作）
        static int compare_string(const std::string& a, const std::string& b);
        static std::string subtract_string(const std::string& a, const std::string& b);
        static std::string multiply_string_by_digit(const std::string& a, int digit);
        static std::string divide_strings(const std::string& a, const std::string& b, int precision, std::string& remainder);
    };

    // ---------- 构造函数 ----------
    inline unlnum::unlnum(uint64_t val) : exp_(0), negative_(false), is_local_(true) {
        uint32_t low = val & 0xFFFFFFFF;
        uint32_t high = val >> 32;
        if (high == 0) {
            local_size_ = 1;
            local_[0] = low;
        }
        else {
            local_size_ = 2;
            local_[0] = low;
            local_[1] = high;
        }
    }

    inline unlnum::unlnum(int64_t val) : exp_(0), negative_(val < 0), is_local_(true) {
        uint64_t abs_val = static_cast<uint64_t>(val < 0 ? -val : val);
        uint32_t low = abs_val & 0xFFFFFFFF;
        uint32_t high = abs_val >> 32;
        if (high == 0) {
            local_size_ = 1;
            local_[0] = low;
        }
        else {
            local_size_ = 2;
            local_[0] = low;
            local_[1] = high;
        }
        if (negative_ && abs_val == 0) negative_ = false;
    }

    inline unlnum::unlnum(double val) {
        char str[64]{};
        snprintf(str, sizeof(str), "%.15f", val);   // 强制定点格式

        if (!*str) {
            *this = fromString(str);
            return;
        }

        char* dot = nullptr;
        char* last_nonzero = nullptr;
        for (char* p = str; *p; ++p) {
            if (*p == '.') {
                dot = p;
                last_nonzero = nullptr;
            }
            else if (dot) {
                if (*p != '0') last_nonzero = p;
            }
        }

        if (!dot) {
            *this = fromString(str);
            return;
        }

        if (last_nonzero) {
            *(last_nonzero + 1) = '\0';
        }
        else {
            *dot = '\0';
        }

        *this = fromString(str);
    }

    inline double unlnum::toDouble() const {
        std::string s = to_string();
        try {
            return std::stod(s);
        }
        catch (...) {
            return std::numeric_limits<double>::infinity();
        }
    }

    inline uint64_t unlnum::toUint64() const {
        if (negative_) throw std::overflow_error("Cannot convert negative number to uint64_t");
        std::string s = to_string();
        size_t dot = s.find('.');
        std::string int_part = (dot == std::string::npos) ? s : s.substr(0, dot);
        if (int_part.front() == '-') int_part.erase(0, 1);
        try {
            return std::stoull(int_part);
        }
        catch (const std::out_of_range&) {
            throw std::overflow_error("Value too large for uint64_t");
        }
        catch (const std::invalid_argument&) {
            throw std::overflow_error("Invalid integer part");
        }
    }

    // ---------- 内存管理 ----------
    inline void unlnum::free_heap() {
        if (!is_local_ && heap_) {
            delete[] heap_;
            heap_ = nullptr;
            size_ = capacity_ = 0;
        }
    }

    inline void unlnum::reserve(uint32_t n) {
        if (is_local_) {
            if (n <= BIG_NUM_LOCAL_SIZE) return;
            uint32_t* new_heap = new uint32_t[n];
            std::copy(local_, local_ + local_size_, new_heap);
            heap_ = new_heap;
            size_ = local_size_;
            capacity_ = n;
            is_local_ = false;
        }
        else {
            if (n <= capacity_) return;
            uint32_t new_cap = std::max(n, capacity_ * 2);
            uint32_t* new_heap = new uint32_t[new_cap];
            std::copy(heap_, heap_ + size_, new_heap);
            delete[] heap_;
            heap_ = new_heap;
            capacity_ = new_cap;
        }
    }

    inline void unlnum::set_size(uint32_t n) {
        if (is_local_) {
            if (n <= BIG_NUM_LOCAL_SIZE) {
                local_size_ = n;
                return;
            }
            reserve(n);
            is_local_ = false;
            size_ = n;
        }
        else {
            size_ = n;
        }
    }

    inline void unlnum::copy_from(const unlnum& other) {
        exp_ = other.exp_;
        negative_ = other.negative_;
        if (other.is_local_) {
            is_local_ = true;
            local_size_ = other.local_size_;
            std::copy(other.local_, other.local_ + local_size_, local_);
        }
        else {
            is_local_ = false;
            size_ = other.size_;
            capacity_ = other.size_;
            heap_ = new uint32_t[capacity_];
            std::copy(other.heap_, other.heap_ + size_, heap_);
        }
    }

    inline void unlnum::move_from(unlnum&& other) {
        exp_ = other.exp_;
        negative_ = other.negative_;
        if (other.is_local_) {
            is_local_ = true;
            local_size_ = other.local_size_;
            std::copy(other.local_, other.local_ + local_size_, local_);
            other.is_local_ = true;
            other.local_size_ = 1;
            other.local_[0] = 0;
        }
        else {
            is_local_ = false;
            heap_ = other.heap_;
            size_ = other.size_;
            capacity_ = other.capacity_;
            other.heap_ = nullptr;
            other.size_ = other.capacity_ = 0;
            other.is_local_ = true;
            other.local_size_ = 1;
            other.local_[0] = 0;
        }
    }

    inline void unlnum::normalize() {
        uint32_t* d = data();
        uint32_t sz = size();
        while (sz > 1 && d[sz - 1] == 0) --sz;
        set_size(sz);
        if (sz == 1 && d[0] == 0) {
            negative_ = false;
            exp_ = 0;
        }
    }

    // ---------- 大整数运算 ----------
    inline void unlnum::add_internal(const uint32_t* a, uint32_t a_len,
        const uint32_t* b, uint32_t b_len,
        std::vector<uint32_t>& result) {
        uint32_t max_len = std::max(a_len, b_len);
        result.resize(max_len + 1, 0);
        uint64_t carry = 0;
        for (uint32_t i = 0; i < max_len; ++i) {
            uint64_t sum = carry;
            if (i < a_len) sum += a[i];
            if (i < b_len) sum += b[i];
            result[i] = (uint32_t)sum;
            carry = sum >> 32;
        }
        if (carry) {
            result[max_len] = (uint32_t)carry;
        }
        else {
            result.pop_back();
        }
    }

    inline void unlnum::sub_internal(const uint32_t* a, uint32_t a_len,
        const uint32_t* b, uint32_t b_len,
        std::vector<uint32_t>& result) {
        result.resize(a_len, 0);
        int64_t borrow = 0;
        for (uint32_t i = 0; i < a_len; ++i) {
            int64_t sub = (i < b_len) ? b[i] : 0;
            int64_t diff = (int64_t)a[i] - sub - borrow;
            if (diff < 0) {
                diff += (1LL << 32);
                borrow = 1;
            }
            else {
                borrow = 0;
            }
            result[i] = (uint32_t)diff;
        }
        while (result.size() > 1 && result.back() == 0) result.pop_back();
    }

    inline void unlnum::mul_internal(const uint32_t* a, uint32_t a_len,
        const uint32_t* b, uint32_t b_len,
        std::vector<uint32_t>& result) {
        if (a_len == 0 || b_len == 0) {
            result.clear();
            return;
        }
        result.assign(a_len + b_len, 0);
        for (uint32_t i = 0; i < a_len; ++i) {
            uint64_t carry = 0;
            for (uint32_t j = 0; j < b_len; ++j) {
                uint64_t prod = (uint64_t)a[i] * b[j] + result[i + j] + carry;
                result[i + j] = (uint32_t)prod;
                carry = prod >> 32;
            }
            if (carry) {
                uint32_t k = i + b_len;
                while (carry) {
                    if (k >= result.size()) result.push_back(0);
                    uint64_t val = result[k] + carry;
                    result[k] = (uint32_t)val;
                    carry = val >> 32;
                    ++k;
                }
            }
        }
        while (result.size() > 1 && result.back() == 0) result.pop_back();
    }

    // ---------- pow10 ----------
    inline unlnum unlnum::pow10(uint64_t k) {
        unlnum result;
        result.set_size(1);
        result.data()[0] = 1;
        result.exp_ = 0;
        result.negative_ = false;

        unlnum base;
        base.set_size(1);
        base.data()[0] = 10;

        while (k > 0) {
            if (k & 1) result = result * base;
            base = base * base;
            k >>= 1;
        }
        return result;
    }

    inline unlnum& unlnum::mul_pow10(uint64_t k) {
        if (k == 0 || isZero()) return *this;
        *this = *this * pow10(k);
        return *this;
    }

    // ---------- sub_abs (已修正：最小指数对齐) ----------
    inline unlnum unlnum::sub_abs(const unlnum& other) const {
        int64_t min_exp = std::min(exp_, other.exp_);
        unlnum a_aligned = *this;
        unlnum b_aligned = other;
        if (exp_ > min_exp) a_aligned.mul_pow10(exp_ - min_exp);
        if (other.exp_ > min_exp) b_aligned.mul_pow10(other.exp_ - min_exp);

        std::vector<uint32_t> diff;
        sub_internal(a_aligned.data(), a_aligned.size(),
            b_aligned.data(), b_aligned.size(), diff);

        unlnum res;
        if (diff.size() <= BIG_NUM_LOCAL_SIZE) {
            res.is_local_ = true;
            res.local_size_ = (uint32_t)diff.size();
            std::copy(diff.begin(), diff.end(), res.local_);
        }
        else {
            res.is_local_ = false;
            res.size_ = (uint32_t)diff.size();
            res.capacity_ = res.size_;
            res.heap_ = new uint32_t[res.capacity_];
            std::copy(diff.begin(), diff.end(), res.heap_);
        }
        res.exp_ = min_exp;
        res.negative_ = false;
        res.normalize();
        return res;
    }

    // ---------- 字符串解析 ----------
    inline unlnum unlnum::fromString(const std::string& str) {
        if (str.empty()) throw std::invalid_argument("Empty string");

        const char* s = str.c_str();
        bool neg = false;
        if (*s == '-') {
            neg = true;
            ++s;
            if (!*s) throw std::invalid_argument("Only minus sign");
        }

        const char* dot = strchr(s, '.');
        std::string int_part, frac_part;
        if (!dot) {
            int_part = s;
        }
        else {
            int_part.assign(s, dot - s);
            frac_part = dot + 1;
            if (frac_part.empty()) throw std::invalid_argument("Dot with no fraction");
            for (char c : frac_part) if (c < '0' || c > '9') throw std::invalid_argument("Invalid fraction");
        }
        for (char c : int_part) if (c < '0' || c > '9') throw std::invalid_argument("Invalid integer");

        size_t int_start = 0;
        while (int_start < int_part.size() && int_part[int_start] == '0') ++int_start;
        if (int_start == int_part.size()) int_part = "0";
        else int_part = int_part.substr(int_start);

        if (neg && int_part == "0" && frac_part.empty())
            throw std::invalid_argument("-0 must be followed by decimal point and digits");

        unlnum result;

        if (int_part != "0") {
            int len = (int)int_part.size();
            for (int i = 0; i < len; i += 9) {
                int block_len = std::min(9, len - i);
                uint32_t block = std::stoul(int_part.substr(i, block_len));
                result.mul_pow10(block_len);
                if (block != 0) {
                    unlnum temp;
                    temp.set_size(1);
                    temp.data()[0] = block;
                    result += temp;
                }
            }
        }
        else {
            result.set_size(1);
            result.data()[0] = 0;
        }

        int64_t frac_len = (int64_t)frac_part.size();
        if (frac_len > 0) {
            unlnum frac;
            int len = (int)frac_part.size();
            for (int i = 0; i < len; i += 9) {
                int end = std::min(i + 9, len);
                uint32_t block = std::stoul(frac_part.substr(i, end - i));
                frac.mul_pow10(end - i);
                if (block != 0) {
                    unlnum temp;
                    temp.set_size(1);
                    temp.data()[0] = block;
                    frac += temp;
                }
            }
            result.mul_pow10(frac_len);
            result += frac;
            result.exp_ = -frac_len;
        }

        result.negative_ = neg;
        result.normalize();
        return result;
    }

    // ---------- to_string ----------
    inline std::string unlnum::to_string() const {
        if (isZero()) return "0";

        unlnum temp = *this;
        temp.negative_ = false;

        std::string digits;
        while (!temp.isZero()) {
            uint32_t remainder = 0;
            uint32_t* d = temp.data();
            uint32_t sz = temp.size();
            for (uint32_t i = sz; i-- > 0; ) {
                uint64_t current = ((uint64_t)remainder << 32) + d[i];
                d[i] = (uint32_t)(current / 10);
                remainder = (uint32_t)(current % 10);
            }
            digits.push_back(char('0' + remainder));
            temp.normalize();
        }
        std::reverse(digits.begin(), digits.end());

        int64_t exp = exp_;
        std::string result;
        if (negative_) result.push_back('-');

        if (exp >= 0) {
            result += digits;
            result.append(exp, '0');
        }
        else {
            int64_t point_pos = (int64_t)digits.size() + exp;
            if (point_pos <= 0) {
                result += "0.";
                result.append(-point_pos, '0');
                result += digits;
            }
            else {
                result.append(digits, 0, point_pos);
                result.push_back('.');
                result.append(digits, point_pos, digits.size() - point_pos);
            }
            size_t dot_pos = result.find('.');
            if (dot_pos != std::string::npos) {
                size_t last_non_zero = result.find_last_not_of('0');
                if (last_non_zero != std::string::npos && last_non_zero > dot_pos) {
                    result.erase(last_non_zero + 1);
                }
                if (result.back() == '.') result.pop_back();
            }
        }
        return result;
    }

    inline bool unlnum::isZero() const {
        const uint32_t* d = data();
        uint32_t sz = size();
        return sz == 1 && d[0] == 0;
    }

    inline int32_t unlnum::sign() const {
        if (isZero()) return 0;
        return negative_ ? -1 : 1;
    }

    // ---------- 比较 (最小指数对齐) ----------
    inline int unlnum::compare(const unlnum& other) const {
        if (negative_ != other.negative_) {
            if (isZero() && other.isZero()) return 0;
            return negative_ ? -1 : 1;
        }
        int64_t min_exp = std::min(exp_, other.exp_);
        unlnum a_aligned = *this;
        unlnum b_aligned = other;
        if (exp_ > min_exp) a_aligned.mul_pow10(exp_ - min_exp);
        if (other.exp_ > min_exp) b_aligned.mul_pow10(other.exp_ - min_exp);

        const uint32_t* a_data = a_aligned.data();
        const uint32_t* b_data = b_aligned.data();
        uint32_t a_len = a_aligned.size();
        uint32_t b_len = b_aligned.size();
        if (a_len != b_len) {
            int cmp_len = (a_len > b_len) ? 1 : -1;
            return negative_ ? -cmp_len : cmp_len;
        }
        for (uint32_t i = a_len; i-- > 0; ) {
            if (a_data[i] != b_data[i]) {
                int cmp_val = (a_data[i] > b_data[i]) ? 1 : -1;
                return negative_ ? -cmp_val : cmp_val;
            }
        }
        return 0;
    }

    inline unlnum unlnum::abs() const {
        unlnum res = *this;
        res.negative_ = false;
        return res;
    }

    inline unlnum unlnum::operator-() const {
        unlnum res = *this;
        if (!res.isZero()) res.negative_ = !res.negative_;
        return res;
    }

    // ---------- 加法 (最小指数对齐) ----------
    inline unlnum& unlnum::operator+=(const unlnum& other) {
        if (negative_ != other.negative_) {
            unlnum abs_this = this->abs();
            unlnum abs_other = other.abs();
            int cmp = abs_this.compare(abs_other);
            if (cmp == 0) {
                *this = unlnum();
                return *this;
            }
            if (cmp > 0) {
                unlnum diff = abs_this.sub_abs(abs_other);
                diff.negative_ = this->negative_;
                *this = diff;
            }
            else {
                unlnum diff = abs_other.sub_abs(abs_this);
                diff.negative_ = other.negative_;
                *this = diff;
            }
            return *this;
        }

        int64_t min_exp = std::min(exp_, other.exp_);
        unlnum a_aligned = *this;
        unlnum b_aligned = other;
        if (exp_ > min_exp) a_aligned.mul_pow10(exp_ - min_exp);
        if (other.exp_ > min_exp) b_aligned.mul_pow10(other.exp_ - min_exp);

        std::vector<uint32_t> sum;
        add_internal(a_aligned.data(), a_aligned.size(),
            b_aligned.data(), b_aligned.size(), sum);

        free_heap();
        if (sum.size() <= BIG_NUM_LOCAL_SIZE) {
            is_local_ = true;
            local_size_ = (uint32_t)sum.size();
            std::copy(sum.begin(), sum.end(), local_);
        }
        else {
            is_local_ = false;
            size_ = (uint32_t)sum.size();
            capacity_ = size_;
            heap_ = new uint32_t[capacity_];
            std::copy(sum.begin(), sum.end(), heap_);
        }
        exp_ = min_exp;
        normalize();
        return *this;
    }

    inline unlnum unlnum::operator+(const unlnum& other) const {
        unlnum res = *this;
        res += other;
        return res;
    }

    // ---------- 乘法 ----------
    inline unlnum& unlnum::operator*=(const unlnum& other) {
        negative_ = (negative_ != other.negative_);
        exp_ = exp_ + other.exp_;

        std::vector<uint32_t> prod;
        mul_internal(data(), size(), other.data(), other.size(), prod);

        free_heap();
        if (prod.size() <= BIG_NUM_LOCAL_SIZE) {
            is_local_ = true;
            local_size_ = (uint32_t)prod.size();
            std::copy(prod.begin(), prod.end(), local_);
        }
        else {
            is_local_ = false;
            size_ = (uint32_t)prod.size();
            capacity_ = size_;
            heap_ = new uint32_t[capacity_];
            std::copy(prod.begin(), prod.end(), heap_);
        }
        normalize();
        if (isZero()) negative_ = false;
        return *this;
    }

    inline unlnum unlnum::operator*(const unlnum& other) const {
        unlnum res = *this;
        res *= other;
        return res;
    }

    // ---------- 除法辅助字符串函数 ----------
    inline int unlnum::compare_string(const std::string& a, const std::string& b) {
        if (a.size() != b.size()) return a.size() < b.size() ? -1 : 1;
        return a.compare(b);
    }

    inline std::string unlnum::subtract_string(const std::string& a, const std::string& b) {
        std::string result;
        size_t i = a.size(), j = b.size();
        int borrow = 0;

        while (i > 0 || j > 0) {
            int digit_a = (i > 0) ? a[--i] - '0' : 0;
            int digit_b = (j > 0) ? b[--j] - '0' : 0;
            int diff = digit_a - digit_b - borrow;
            if (diff < 0) {
                diff += 10;
                borrow = 1;
            }
            else {
                borrow = 0;
            }
            result.push_back(char('0' + diff));
        }

        std::reverse(result.begin(), result.end());

        size_t first_nonzero = result.find_first_not_of('0');
        if (first_nonzero != std::string::npos) {
            result.erase(0, first_nonzero);
        }
        else {
            result = "0";  
        }

        return result;
    }

    inline std::string unlnum::multiply_string_by_digit(const std::string& a, int digit) {
        if (digit == 0) return "0";
        std::string result;
        int carry = 0;
        for (size_t i = a.size(); i-- > 0; ) {  
            int prod = (a[i] - '0') * digit + carry;
            result.push_back(char('0' + (prod % 10)));
            carry = prod / 10;
        }
        if (carry) result.push_back(char('0' + carry));
        std::reverse(result.begin(), result.end());
        return result;
    }


    inline std::string unlnum::divide_strings(const std::string& a, const std::string& b, int precision, std::string& remainder) {
        std::string quotient;
        std::string cur;        // 当前被减数

        // 整数部分：逐位拉取
        for (size_t i = 0; i < a.size(); ++i) {
            cur.push_back(a[i]);
            // 去除前导零（保留至少一个字符）
            while (cur.size() > 1 && cur[0] == '0')
                cur.erase(0, 1);

            int digit = 0;
            for (int d = 9; d >= 0; --d) {
                std::string mult = multiply_string_by_digit(b, d);
                if (compare_string(mult, cur) <= 0) {
                    digit = d;
                    break;
                }
            }
            quotient.push_back(char('0' + digit));
            cur = subtract_string(cur, multiply_string_by_digit(b, digit));
        }

        // 去除商的前导零
        size_t first_not_zero = quotient.find_first_not_of('0');
        if (first_not_zero == std::string::npos)
            quotient = "0";
        else
            quotient = quotient.substr(first_not_zero);

        // 小数部分
        if (precision > 0 && cur != "0") {
            quotient.push_back('.');
            for (int i = 0; i < precision; ++i) {
                if (cur == "0" || cur.empty()) break;
                cur.push_back('0');
                int digit = 0;
                for (int d = 9; d >= 0; --d) {
                    std::string mult = multiply_string_by_digit(b, d);
                    if (compare_string(mult, cur) <= 0) {
                        digit = d;
                        break;
                    }
                }
                quotient.push_back(char('0' + digit));
                cur = subtract_string(cur, multiply_string_by_digit(b, digit));
            }
        }
        remainder = cur;
        return quotient;
    }

    // ---------- 除法 ----------
    inline unlnum unlnum::operator/(const unlnum& other) const {
        if (other.isZero()) throw std::runtime_error("Division by zero");
        if (isZero()) return unlnum();

        bool res_neg = negative_ != other.negative_;
        unlnum a = this->abs();
        unlnum b = other.abs();

        int64_t a_frac = (a.exp_ < 0) ? -a.exp_ : 0;
        int64_t b_frac = (b.exp_ < 0) ? -b.exp_ : 0;

        a.exp_ = 0;
        b.exp_ = 0;

        std::string a_str = a.to_string();
        std::string b_str = b.to_string();

        const int PRECISION = 100;
        std::string remainder;
        std::string quotient_str = divide_strings(a_str, b_str, PRECISION, remainder);

        unlnum result = unlnum::fromString(quotient_str);
        result.exp_ += (b_frac - a_frac);
        result.normalize();
        result.negative_ = res_neg;
        result.normalize();
        return result;
    }
}
#endif // KRNLN_BIG_NUM_HPP