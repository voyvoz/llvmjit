#ifndef LLVMTEST_VISITOR_HPP
#define LLVMTEST_VISITOR_HPP

#include "operator.hpp"

namespace qalgebra {

class visitor {
protected:
    visitor() = default;

public:
    virtual ~visitor() = default;
    //virtual void visit(algebra_optr op) = 0;
    virtual void visit(std::shared_ptr<project> op) = 0;
    virtual void visit(std::shared_ptr<filter> op) = 0;
    virtual void visit(std::shared_ptr<node_scan> op) = 0;
};

class codegen_visitor : public visitor {

public:
    codegen_visitor() = default;

    /*void visit(algebra_optr op) override {
        std::cout << "Visit codegen base " << std::endl;
        //op->accept(*this);
    }*/

    virtual void visit(std::shared_ptr<project> op) override {
        std::cout << "Visit codegen project " << std::endl;
    }

    virtual void visit(std::shared_ptr<filter> op) override {
        std::cout << "Visit codegen filter " << std::endl;
    }

    virtual void visit(std::shared_ptr<node_scan> op) override {
        std::cout << "Visit codegen node scan " << std::endl;
    }
};

}

#endif //LLVMTEST_VISITOR_HPP
