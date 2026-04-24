#pragma once

#include <compare>
#include <iostream>

class CowString {
public:
    CowString();
    CowString(const CowString& other);
    CowString(const char* s);
    CowString(size_t n, char c);
    CowString(char c);
    ~CowString();

    CowString& operator=(const CowString& other);

    void swap(CowString& other);

    const char& operator[](size_t i) const;
    char& operator[](size_t i);

    size_t size() const;
    size_t length() const;
    size_t capacity() const;

    void reserve(size_t new_cap);
    void push_back(char c);
    void pop_back();

    const char& front() const;
    char& front();
    const char& back() const;
    char& back();

    CowString& operator+=(const CowString& other);

    size_t find(const CowString& other) const;
    size_t rfind(const CowString& other) const;
    CowString substr(size_t start, size_t count) const;
    bool empty() const;
    void clear();
    void shrink_to_fit();

    const char* data() const;
    char* data();

private:
    struct StringCnt {
        char* ptr = nullptr;
        char* str = nullptr;
        int* use_count = nullptr;

        StringCnt(size_t n);
    };

    size_t sz_{};
    size_t cap_{15};
    StringCnt arr_;

    void allocate_memory(size_t new_cap);
    bool check_non_exclusive_and_allocate(size_t new_cap);
};

CowString operator+(const CowString& a, const CowString& b);

bool operator==(const CowString& a, const CowString& b);
std::strong_ordering operator<=>(const CowString& a, const CowString& b);

std::istream& operator>>(std::istream& in, CowString& str);
std::ostream& operator<<(std::ostream& out, const CowString& str);