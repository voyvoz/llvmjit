#ifndef LLVMTEST_OPERATOR_HPP
#define LLVMTEST_OPERATOR_HPP

#include <memory>
#include <vector>
#include <iostream>

namespace qalgebra {

enum class op_type {
    none,
    any,
    node_scan,
    filter,
    project,
    foreach_relationship,
};

class base_op;
using algebra_optr = std::shared_ptr<base_op>;
using algebra_optr_list = std::vector<algebra_optr>;

class visitor;

class base_op {
protected:
    base_op() = default;
    base_op(algebra_optr inp) { inputs_.push_back(inp); }
    base_op(std::initializer_list<algebra_optr> lst) : inputs_(lst) {}

public:
    virtual ~base_op() = default;
    virtual op_type type() const = 0;
    virtual void print(std::ostream& os) const = 0;
    virtual algebra_optr copy() const = 0;
    virtual algebra_optr deep_copy() const = 0;

    virtual void accept(visitor& vis) = 0;

    const algebra_optr_list& inputs() const { return inputs_; }
    algebra_optr input() const { return inputs_.front(); }
    bool has_inputs() const { return !inputs_.empty(); }
    void add_input(algebra_optr inp) { inputs_.push_back(inp); }

protected:
    algebra_optr deep_copy_inputs(algebra_optr op) const;

    algebra_optr_list inputs_;
};

/* ---------------------------------------------------------------- */

class project : public base_op, public std::enable_shared_from_this<project> {
public:
    project() = default;
    project(algebra_optr inp) : base_op(inp) {}
    op_type type() const override { return op_type::project; };
    void print(std::ostream& os) const override { os << "Project"; }
    algebra_optr copy() const override;
    algebra_optr deep_copy() const override;

    void accept(visitor& vis) override;
};

inline algebra_optr Project(algebra_optr inp) { return std::make_shared<project>(inp); }

/* ---------------------------------------------------------------- */

class filter : public base_op, public std::enable_shared_from_this<filter> {
public:
    filter() = default;
    filter(algebra_optr inp) : base_op(inp) {}
    op_type type() const override { return op_type::filter; };
    void print(std::ostream& os) const override { os << "Filter"; }
    algebra_optr copy() const override;
    algebra_optr deep_copy() const override;

    void accept(visitor& vis) override;
};

inline algebra_optr Filter(algebra_optr inp) { return std::make_shared<filter>(inp); }

/* ---------------------------------------------------------------- */

class node_scan : public base_op, public std::enable_shared_from_this<node_scan> {
public:
    node_scan() = default;
    op_type type() const override { return op_type::node_scan; };

    void print(std::ostream& os) const override { os << "NodeScan"; }
    algebra_optr copy() const override;
    algebra_optr deep_copy() const override;

    void accept(visitor& vis) override;
};

inline algebra_optr NodeScan() { return std::make_shared<node_scan>(); }

/* ---------------------------------------------------------------- */



}

#endif //LLVMTEST_OPERATOR_HPP
