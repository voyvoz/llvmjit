#ifndef LLVMTEST_VMI_HPP
#define LLVMTEST_VMI_HPP

#include <cstdint>
#include <array>
#include <iostream>

namespace vmi{
    enum Op {
        alloc_i32 = 1,
        alloc_i64,
        alloc_f,
        load_i32,
        load_i64,
        load_f,
        store_i32,
        store_i64,
        store_f,
        add_i32,
        add_i64,
        sub_i32,
        sub_i64,
        mult_i32,
        mult_i64,
        add_f,
        sub_f,
        mult_f,
        eq_i32,
        eq_i64,
        eq_f,
        ne_i32,
        ne_i64,
        ne_f,
        gt_i32,
        gt_i64,
        gt_f,
        ge_i32,
        ge_i64,
        ge_f,
        lt_i32,
        lt_i64,
        lt_f,
        le_i32,
        le_i64,
        le_f,
        shl_i32,
        shl_i64,
        shr_i32,
        shr_i64,
        and_i32,
        and_i64,
        or_i32,
        or_i64,
        xor_i32,
        xor_i64,
        call_void_i32,
        call_void_i64,
        ret
    };

    struct alignas(64) reg {
        uint32_t *x;
        reg() {
            x = new uint32_t[20];
        }
    };

    struct instr {
        Op op;
        uint32_t *a1;
        uint32_t *a2;
        uint32_t *a3;
        uint32_t lit;
    };

    class interpreter {
        uint32_t *regs[5];
        uint32_t n = 5;
        std::vector<std::vector<int>> values;
        std::map<std::string, uint32_t*> stack;
    public:
        interpreter() {
            //regs = new uint32_t*[5];

            for(auto & reg : regs) {
                reg = new uint32_t;
            }
        }

        void run(instr* ip) {
            for(int i = 0; i < 5; i++) {
                std::cout << i << ": " << *regs[i] << std::endl;
            }
            int i = 0;
            while(i < 3) {
                std::cout << "Instr: " << ip->op << std::endl;
                switch((ip)->op) {
                    case Op::alloc_i32:
                        *ip->a2 > 1 ?
                            stack[*(std::string*)(ip->a1)] = (uint32_t*)new int32_t :
                            stack[*(std::string*)(ip->a1)] = (uint32_t*)new int32_t[*ip->a2];
                        break;
                    case Op::alloc_i64:
                        *ip->a2 > 1 ?
                                stack[*(std::string*)(ip->a1)] = (uint32_t*)new int64_t :
                                stack[*(std::string*)(ip->a1)] = (uint32_t*)new int64_t[*ip->a2];
                        break;
                    case Op::alloc_f:
                        *ip->a2 > 1 ?
                                stack[*(std::string*)(ip->a1)] = (uint32_t*)new double :
                                stack[*(std::string*)(ip->a1)] = (uint32_t*)new double[*ip->a2];
                        break;
                    case Op::store_i32:
                        regs[*ip->a1] = (uint32_t*)new int32_t;
                        *((int32_t*)(regs[*ip->a1])) = *((int32_t*)(ip->a2));
                        break;
                    case Op::store_i64:
                        regs[*ip->a1] = (uint32_t*)new int64_t;
                        *((int64_t*)(regs[*ip->a1])) = *((int64_t*)(ip->a2));
                        break;
                    case Op::store_f:
                        regs[*ip->a1] = (uint32_t*)new double;
                        *((double*)(regs[*ip->a1])) = *((double*)(ip->a2));
                        break;
                    case Op::add_i32:
                        *((int32_t*)(regs[*ip->a1]))=*((int32_t*)(regs[*ip->a2])) + *((int32_t*)(regs[*ip->a3]));
                        break;
                    case Op::add_i64:
                        *((int64_t*)(regs[*ip->a1]))=*((int64_t*)(regs[*ip->a2])) + *((int64_t*)(regs[*ip->a3]));
                        break;
                    case Op::sub_i32:
                        *((int32_t*)(regs[*ip->a1]))=*((int32_t*)(regs[*ip->a2])) - *((int32_t*)(regs[*ip->a3]));
                        break;
                    case Op::sub_i64:
                        *((int64_t*)(regs[*ip->a1]))=*((int64_t*)(regs[*ip->a2])) - *((int64_t*)(regs[*ip->a3]));
                        break;
                    case Op::mult_i32:
                        *((int32_t*)(regs[*ip->a1]))=*((int32_t*)(regs[*ip->a2])) * *((int32_t*)(regs[*ip->a3]));
                        break;
                    case Op::mult_i64:
                        *((int64_t*)(regs[*ip->a1]))=*((int64_t*)(regs[*ip->a2])) * *((int64_t*)(regs[*ip->a3]));
                        break;
                    case Op::add_f:
                        *((double*)(regs[*ip->a1]))=*((double*)(regs[*ip->a2])) + *((double*)(regs[*ip->a3]));
                        break;
                    case Op::sub_f:
                        *((double*)(regs[*ip->a1]))=*((double*)(regs[*ip->a2])) - *((double*)(regs[*ip->a3]));
                        break;
                    case Op::mult_f:
                        *((double*)(regs[*ip->a1]))=*((double*)(regs[*ip->a2])) * *((double*)(regs[*ip->a3]));
                        break;
                    case Op::eq_i32:
                        *((int32_t*)(regs[*ip->a1]))=*((int32_t*)(regs[*ip->a2])) == *((int32_t*)(regs[*ip->a3]));
                        break;
                    case Op::eq_i64:
                        *((int64_t*)(regs[*ip->a1]))=*((int64_t*)(regs[*ip->a2])) == *((int64_t*)(regs[*ip->a3]));
                        break;
                    case Op::eq_f:
                        *((double*)(regs[*ip->a1]))=*((double*)(regs[*ip->a2])) == *((double*)(regs[*ip->a3]));
                        break;
                    case Op::ne_i32:
                        *((int32_t*)(regs[*ip->a1]))=*((int32_t*)(regs[*ip->a2])) != *((int32_t*)(regs[*ip->a3]));
                        break;
                    case Op::ne_i64:
                        *((int64_t*)(regs[*ip->a1]))=*((int64_t*)(regs[*ip->a2])) != *((int64_t*)(regs[*ip->a3]));
                        break;
                    case Op::ne_f:
                        *((double*)(regs[*ip->a1]))=*((double*)(regs[*ip->a2])) != *((double*)(regs[*ip->a3]));
                        break;
                    case Op::gt_i32:
                        *((int32_t*)(regs[*ip->a1]))=*((int32_t*)(regs[*ip->a2])) > *((int32_t*)(regs[*ip->a3]));
                        break;
                    case Op::gt_i64:
                        *((int64_t*)(regs[*ip->a1]))=*((int64_t*)(regs[*ip->a2])) > *((int64_t*)(regs[*ip->a3]));
                        break;
                    case Op::gt_f:
                        *((double*)(regs[*ip->a1]))=*((double*)(regs[*ip->a2])) > *((double*)(regs[*ip->a3]));
                        break;
                    case Op::ge_i32:
                        *((int32_t*)(regs[*ip->a1]))=*((int32_t*)(regs[*ip->a2])) >= *((int32_t*)(regs[*ip->a3]));
                        break;
                    case Op::ge_i64:
                        *((int64_t*)(regs[*ip->a1]))=*((int64_t*)(regs[*ip->a2])) >= *((int64_t*)(regs[*ip->a3]));
                        break;
                    case Op::ge_f:
                        *((double*)(regs[*ip->a1]))=*((double*)(regs[*ip->a2])) >= *((double*)(regs[*ip->a3]));
                        break;
                    case Op::lt_i32:
                        *((int32_t*)(regs[*ip->a1]))=*((int32_t*)(regs[*ip->a2])) < *((int32_t*)(regs[*ip->a3]));
                        break;
                    case Op::lt_i64:
                        *((int64_t*)(regs[*ip->a1]))=*((int64_t*)(regs[*ip->a2])) < *((int64_t*)(regs[*ip->a3]));
                        break;
                    case Op::lt_f:
                        *((double*)(regs[*ip->a1]))=*((double*)(regs[*ip->a2])) < *((double*)(regs[*ip->a3]));
                        break;
                    case Op::le_i32:
                        *((int32_t*)(regs[*ip->a1]))=*((int32_t*)(regs[*ip->a2])) <= *((int32_t*)(regs[*ip->a3]));
                        break;
                    case Op::le_i64:
                        *((int64_t*)(regs[*ip->a1]))=*((int64_t*)(regs[*ip->a2])) <= *((int64_t*)(regs[*ip->a3]));
                        break;
                    case Op::le_f:
                        *((double*)(regs[*ip->a1]))=*((double*)(regs[*ip->a2])) <= *((double*)(regs[*ip->a3]));
                        break;
                    case Op::shl_i32:
                        *((int32_t*)(regs[*ip->a1]))=*((int32_t*)(regs[*ip->a2])) << *((int32_t*)(regs[*ip->a3]));
                        break;
                    case Op::shl_i64:
                        *((int64_t*)(regs[*ip->a1]))=*((int64_t*)(regs[*ip->a2])) << *((int64_t*)(regs[*ip->a3]));
                        break;
                    case Op::shr_i32:
                        *((int32_t*)(regs[*ip->a1]))=*((int32_t*)(regs[*ip->a2])) >> *((int32_t*)(regs[*ip->a3]));
                        break;
                    case Op::shr_i64:
                        *((int64_t*)(regs[*ip->a1]))=*((int64_t*)(regs[*ip->a2])) >> *((int64_t*)(regs[*ip->a3]));
                        break;
                    case Op::and_i32:
                        *((int32_t*)(regs[*ip->a1]))=*((int32_t*)(regs[*ip->a2])) & *((int32_t*)(regs[*ip->a3]));
                        break;
                    case Op::and_i64:
                        *((int64_t*)(regs[*ip->a1]))=*((int64_t*)(regs[*ip->a2])) & *((int64_t*)(regs[*ip->a3]));
                        break;
                    case Op::or_i32:
                        *((int32_t*)(regs[*ip->a1]))=*((int32_t*)(regs[*ip->a2])) | *((int32_t*)(regs[*ip->a3]));
                        break;
                    case Op::or_i64:
                        *((int64_t*)(regs[*ip->a1]))=*((int64_t*)(regs[*ip->a2])) | *((int64_t*)(regs[*ip->a3]));
                        break;
                    case Op::xor_i32:
                        *((int32_t*)(regs[*ip->a1]))=*((int32_t*)(regs[*ip->a2])) ^ *((int32_t*)(regs[*ip->a3]));
                        break;
                    case Op::xor_i64:
                        *((int64_t*)(regs[*ip->a1]))=*((int64_t*)(regs[*ip->a2])) ^ *((int64_t*)(regs[*ip->a3]));
                        break;
                    case Op::call_void_i32: {
                        auto fct = (void(*)(int32_t))(ip->lit);
                        fct(*(int32_t*)(regs[*ip->a1]));
                    }
                        break;
                    case Op::call_void_i64: {
                        auto fct = (void(*)(int64_t))(ip->lit);
                        fct(*(int64_t*)(regs[*ip->a1]));
                    }
                        break;
                }
                i++;
                ip++;
            }
            for(int i = 0; i < 5; i++) {
                std::cout << i << ": " << regs[i][0] << std::endl;
            }
        }

    };
}


#endif //LLVMTEST_VMI_HPP
