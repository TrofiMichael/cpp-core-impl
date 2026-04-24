#include "CowString.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

CowString::CowString()
    : arr_(cap_) {
    arr_.str[0] = '\0';
}

CowString::CowString(const CowString& other)
    : sz_(other.sz_),
      cap_(other.cap_),
      arr_(other.arr_) {
    ++*arr_.use_count;
}

CowString::CowString(const char* s)
    : sz_(strlen(s)),
      cap_(sz_),
      arr_(sz_) {
    memmove(arr_.str, s, sz_);
    arr_.str[sz_] = '\0';
}

CowString::CowString(size_t n, char c)
    : sz_(n),
      cap_(sz_),
      arr_(sz_) {
    memset(arr_.str, c, n);
    arr_.str[n] = '\0';
}

CowString::CowString(char c)
    : CowString(1, c) {
}

CowString::~CowString() {
    if (--*arr_.use_count == 0) {
        delete[] arr_.ptr;
    }
}

CowString& CowString::operator=(const CowString& other) {
    if (this == &other) {
        return *this;
    }

    CowString copy(other);
    swap(copy);
    return *this;
}

void CowString::swap(CowString& other) {
    std::swap(arr_, other.arr_);
    sz_ = other.sz_;
    cap_ = other.cap_;
}

const char& CowString::operator[](size_t i) const {
    return arr_.str[i];
}

char& CowString::operator[](size_t i) {
    check_non_exclusive_and_allocate(cap_);
    return arr_.str[i];
}

size_t CowString::size() const {
    return sz_;
}

size_t CowString::length() const {
    return sz_;
}

size_t CowString::capacity() const {
    return cap_;
}

void CowString::reserve(size_t new_cap) {
    if (check_non_exclusive_and_allocate(new_cap)) {
        return;
    }

    StringCnt new_arr(new_cap);
    memmove(new_arr.str, arr_.str, sz_ + 1);
    std::swap(arr_, new_arr);
    cap_ = new_cap;
    if (--*new_arr.use_count == 0) {
        delete[] new_arr.ptr;
    }
}

void CowString::push_back(char c) {
    if (sz_ == cap_) {
        reserve(std::max(2 * cap_, static_cast<size_t>(1)));
    } else {
        check_non_exclusive_and_allocate(cap_);
    }
    arr_.str[sz_] = c;
    ++sz_;
    arr_.str[sz_] = '\0';
}

void CowString::pop_back() {
    if (sz_ == 0) {
        return;
    }

    check_non_exclusive_and_allocate(cap_);
    --sz_;
    arr_.str[sz_] = '\0';
}

const char& CowString::front() const {
    return arr_.str[0];
}

char& CowString::front() {
    check_non_exclusive_and_allocate(cap_);
    return arr_.str[0];
}

const char& CowString::back() const {
    return arr_.str[sz_ - 1];
}

char& CowString::back() {
    check_non_exclusive_and_allocate(cap_);
    return arr_.str[sz_ - 1];
}

CowString& CowString::operator+=(const CowString& other) {
    if (cap_ < sz_ + other.size()) {
        reserve(sz_ + other.size());
    } else {
        check_non_exclusive_and_allocate(cap_);
    }

    memmove(arr_.str + sz_, other.data(), other.size() + 1);
    sz_ += other.size();
    return *this;
}

size_t CowString::find(const CowString& other) const {
    for (size_t i = 0; i + other.size() <= sz_; ++i) {
        if (memcmp(arr_.str + i, other.data(), other.size()) == 0) {
            return i;
        }
    }
    return length();
}

size_t CowString::rfind(const CowString& other) const {
    for (ssize_t i = static_cast<ssize_t>(sz_) - static_cast<ssize_t>(other.size()); i >= 0; --i) {
        if (memcmp(arr_.str + i, other.data(), other.size()) == 0) {
            return i;
        }
    }
    return length();
}

CowString CowString::substr(size_t start, size_t count) const {
    if (start >= sz_) {
        throw std::out_of_range("CowString::substr, start out of range");
    }

    count = std::min(count, sz_ - start);
    CowString res(count, '\0');
    memmove(res.data(), arr_.str + start, count);
    return res;
}

bool CowString::empty() const {
    return sz_ == 0;
}

void CowString::clear() {
    check_non_exclusive_and_allocate(cap_);
    memset(arr_.str, '\0', sz_);
    sz_ = 0;
}

void CowString::shrink_to_fit() {
    if (cap_ > sz_) {
        reserve(sz_);
    }
}

const char* CowString::data() const {
    return arr_.str;
}

char* CowString::data() {
    check_non_exclusive_and_allocate(cap_);
    return arr_.str;
}

CowString::StringCnt::StringCnt(size_t n)
    : ptr(new char[n + sizeof(int) + 1]),
      str(ptr + sizeof(int)),
      use_count(reinterpret_cast<int*>(ptr)) {
    *use_count = 1;
}

void CowString::allocate_memory(size_t new_cap) {
    StringCnt new_arr(new_cap);
    memmove(new_arr.str, arr_.str, sz_ + 1);
    if (--*arr_.use_count == 0) {
        delete[] arr_.ptr;
    }
    arr_ = new_arr;
}

bool CowString::check_non_exclusive_and_allocate(size_t new_cap) {
    if (*arr_.use_count > 1) {
        allocate_memory(new_cap);
        return true;
    }
    return false;
}

CowString operator+(const CowString& a, const CowString& b) {
    CowString res = a;
    res += b;
    return res;
}

bool operator==(const CowString& a, const CowString& b) {
    if (a.size() != b.size()) {
        return false;
    }

    return memcmp(a.data(), b.data(), a.size()) == 0;
}

std::strong_ordering operator<=>(const CowString& a, const CowString& b) {
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) {
        if (a[i] == b[i]) {
            continue;
        }
        return a[i] <=> b[i];
    }
    return a.size() <=> b.size();
}

std::istream& operator>>(std::istream& in, CowString& str) {
    str.clear();

    char c;
    while (in.get(c) && std::isspace(c, in.getloc())) {
    }

    while (in && !std::isspace(c, in.getloc())) {
        str.push_back(c);
        if (!in.get(c)) {
            break;
        }
    }

    if (!in.eof()) {
        in.unget();
    }
    return in;
}

std::ostream& operator<<(std::ostream& out, const CowString& str) {
    return out << str.data();
}