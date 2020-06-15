#include "operator.hpp"
#include "visitor.hpp"

using namespace qalgebra;

/*void base_op::accept(visitor& vis) {
    vis.visit(shared_from_this());
    for (auto inp : inputs_) {
        vis.visit(inp);
    }
}*/

algebra_optr base_op::deep_copy_inputs(algebra_optr op) const {
    for (auto inp : inputs_) {
        op->inputs_.push_back(inp->deep_copy());
    }
    return op;
}

algebra_optr project::copy() const {
    return std::make_shared<project>();
}

algebra_optr project::deep_copy() const {
    // auto op = copy();
    return deep_copy_inputs(copy());
}

void project::accept(visitor& vis) {
    vis.visit(shared_from_this());
    for (auto inp : inputs_) {
        inp->accept(vis);
    }
}

algebra_optr filter::copy() const {
    return std::make_shared<filter>();
}

algebra_optr filter::deep_copy() const {
    // auto op = copy();
    return deep_copy_inputs(copy());
}

void filter::accept(visitor& vis) {
    vis.visit(shared_from_this());
    for (auto inp : inputs_) {
        inp->accept(vis);
    }
}

algebra_optr node_scan::copy() const {
    return std::make_shared<filter>();
}

algebra_optr node_scan::deep_copy() const {
    // auto op = copy();
    return deep_copy_inputs(copy());
}

void node_scan::accept(visitor& vis) {
    vis.visit(shared_from_this());
    for (auto inp : inputs_) {
        inp->accept(vis);
    }
}