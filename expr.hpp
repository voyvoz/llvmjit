#ifndef LLVMTEST_EXPR_HPP
#define LLVMTEST_EXPR_HPP

#include <string>

namespace qalgebra {

enum expr_type {
    STRING,
    DOUBLE,
    UINT,
    PTIME
};

class expr {
public:
    expr() = default;
    virtual ~expr() = default;
};

class p_expr : public expr {
    expr_type type_;
    std::string name_;
public:
    p_expr(expr_type type, std::string &name) : type_(type), name_(name) {}
};

}


#endif //LLVMTEST_EXPR_HPP
