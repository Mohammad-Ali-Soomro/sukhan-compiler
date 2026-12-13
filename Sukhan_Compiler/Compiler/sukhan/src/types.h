// ============================================================================
//  types.h  -  The type representation used by every phase of sukhanc.
//
//  Sukhan has a deliberately small type system:
//      int        64-bit signed integer
//      bool       true / false (stored as 0 / 1)
//      void       only as a function return type
//      ClassName  an object of a user-defined class or struct
//  plus fixed-size arrays of int or bool ("int a[10];") and unsized array
//  parameters ("int a[]"), which are passed by reference like in C++.
// ============================================================================
#ifndef SUKHAN_TYPES_H
#define SUKHAN_TYPES_H

#include <string>

struct Type {
    enum Kind { Int, Bool, Void, Class, Error };

    Kind kind = Error;
    std::string cls;      // class name, only meaningful when kind == Class
    bool isArray = false; // true for "int a[10]" and for "int a[]" params
    int size = 0;         // number of elements; 0 means unsized (array param)

    Type() = default;
    explicit Type(Kind k) : kind(k) {}

    static Type classType(const std::string& name) {
        Type t(Class);
        t.cls = name;
        return t;
    }

    // The element type of an array type (e.g. int[10] -> int).
    Type element() const {
        Type t = *this;
        t.isArray = false;
        t.size = 0;
        return t;
    }

    bool isScalar() const { return !isArray && (kind == Int || kind == Bool); }
    bool isError() const { return kind == Error; }

    // Two types are "the same" when kind, class name and array-ness agree.
    // Array sizes are ignored so that int[10] can be passed to an int[] param.
    bool sameAs(const Type& o) const {
        return kind == o.kind && cls == o.cls && isArray == o.isArray;
    }

    std::string str() const {
        std::string s;
        switch (kind) {
            case Int:   s = "int"; break;
            case Bool:  s = "bool"; break;
            case Void:  s = "void"; break;
            case Class: s = cls; break;
            case Error: s = "<error>"; break;
        }
        if (isArray) s += size > 0 ? "[" + std::to_string(size) + "]" : "[]";
        return s;
    }
};

#endif
