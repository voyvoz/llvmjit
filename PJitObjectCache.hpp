#ifndef PJITOBJECTCACHE_HPP
#define PJITOBJECTCACHE_HPP

#include <libpmemobj++/make_persistent.hpp>
#include <libpmemobj++/p.hpp>
#include <libpmemobj++/persistent_ptr.hpp>
#include <libpmemobj++/transaction.hpp>
#include <libpmemobj++/utils.hpp>
#include <libpmemobj++/container/concurrent_hash_map.hpp>
#include <libpmemobj++/container/string.hpp>
#include <libpmemobj++/container/array.hpp>
#include <libpmem.h>

#include "llvm/ADT/Optional.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ExecutionEngine/ObjectCache.h"
#include "llvm/ExecutionEngine/Orc/LLJIT.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/iterator_range.h"
#include "llvm/ExecutionEngine/ExecutionEngine.h"
#include "llvm/ExecutionEngine/JITSymbol.h"
#include "llvm/ExecutionEngine/Orc/CompileUtils.h"
#include "llvm/ExecutionEngine/Orc/IRCompileLayer.h"
#include "llvm/ExecutionEngine/Orc/LambdaResolver.h"
#include "llvm/ExecutionEngine/Orc/RTDyldObjectLinkingLayer.h"
#include "llvm/ExecutionEngine/Orc/Core.h"
#include "llvm/ExecutionEngine/RTDyldMemoryManager.h"
#include "llvm/ExecutionEngine/SectionMemoryManager.h"
#include <llvm/ExecutionEngine/JITEventListener.h>
#include "llvm/IR/DataLayout.h"
#include "llvm/IR/Mangler.h"
#include "llvm/Support/DynamicLibrary.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Target/TargetMachine.h"
#include <llvm/Transforms/IPO/PassManagerBuilder.h>
#include <llvm/IR/LegacyPassManager.h>
#include "nv_util.hpp"
#include "polymorphic_string.hpp"

#include <unistd.h>
#include <stdio.h>
#include <sstream>
#include <cstdint>
#define POOLSIZE ((unsigned long)(1024 * 1024 * 1024)) /* 256 MB */

namespace pmemobj_exp = pmem::obj::experimental;
using pmem::obj::make_persistent;
using pmem::obj::p;
using pmem::obj::persistent_ptr;
using pmem::obj::transaction;
using pmem::obj::pool;
using pmem::obj::concurrent_hash_map;
using pmem::obj::array;
using namespace llvm;
using namespace llvm::orc;
using pstring = pmem::obj::string;
using string_t = polymorphic_string;
using uint8 = uint8_t;
using uint16 = uint16_t;
using uint32 = uint32_t;
using uint64 = uint64_t;

class string_hasher {
	/* hash multiplier used by fibonacci hashing */
	static const size_t hash_multiplier = 11400714819323198485ULL;

	public:
	size_t operator()(const string_t &str) const {
		return hash(str.c_str(), str.size());
	}

	private:
	size_t hash(const char *str, size_t size) const {
		size_t h = 0;
		for (size_t i = 0; i < size; ++i) {
			h = static_cast<size_t>(str[i]) ^ (h * hash_multiplier);
		}
		return h;
	}
};


class PJitObjectCache : public ObjectCache {
	using PObjCache = concurrent_hash_map<string_t, string_t, string_hasher>;
	char *LAYOUT = "QCACHE";
	struct PCache {
		persistent_ptr<PObjCache> cache;
	};

	pool<PCache> cache_pool_;
	std::string Dir_;
	std::string path;
	public:
	PJitObjectCache(std::string Dir) : Dir_(Dir) {
		path = "/mnt/pmem0/qengine/code";
		if(file_exists(path.c_str()) != 0) {
			std::cout << "Create pool" << std::endl;		
			cache_pool_ = pool<PCache>::create(path.c_str(), LAYOUT, POOLSIZE, S_IRWXU);
			transaction::run(cache_pool_, [&] {
					cache_pool_.root()->cache = make_persistent<PObjCache>();
					cache_pool_.root()->cache->runtime_initialize();		
					});
		} else {
			std::cout << "Exists" << std::endl;
			cache_pool_ = pool<PCache>::open(path.c_str(), LAYOUT);
		}

	}

	void notifyObjectCompiled(const Module *M, MemoryBufferRef Obj) override {
		auto pc = cache_pool_.root();

		PObjCache::accessor acc;
		pc->cache->insert(acc, string_t(std::string(M->getModuleIdentifier())));
		acc->second = string_t(Obj.getBufferStart(), Obj.getBufferSize());
		acc.release();

		try {
			pc->cache->defragment();
		} catch (const pmem::defrag_error &e) {
			std::cerr << "Defragmentation exception: " << e.what()
				<< std::endl;
			throw;
		} catch (const pmem::lock_error &e) {
			std::cerr << "Defragmentation exception: " << e.what()
				<< std::endl;
			throw;
		} catch (const std::range_error &e) {
			std::cerr << "Defragmentation exception: " << e.what()
				<< std::endl;
			throw;
		} catch (const std::runtime_error &e) {
			std::cerr << "Defragmentation exception: " << e.what()
				<< std::endl;
			throw;
		}
		cache_pool_.close();
	}

	std::unique_ptr<MemoryBuffer> getObject(const Module *M) override {
		assert(M && "Lookup requires module");

		auto pc = cache_pool_.root();
		char* ret;
		auto c = new char[992];
		int buf_size;
		{
			PObjCache::accessor acc;
			auto p = pc->cache->find(acc, string_t(std::string(M->getModuleIdentifier())));
			if(p) {
				buf_size = acc->second.size();
				ret = new char[buf_size];
				std::memcpy(ret, (char*)acc->second.c_str(), buf_size);
			} else {
				return nullptr;
			}
		}
		cache_pool_.root()->cache->defragment();
		cache_pool_.close();
		return MemoryBuffer::getMemBufferCopy(std::string(ret, buf_size));
	}

	Expected<Optional<std::unique_ptr<MemoryBuffer>>> getCachedObject(const Module &M) {
		auto R = getCacheFileName(M.getModuleIdentifier());
		if (!R.hasValue())
			return None;
		
		std::string F = std::move(R.getValue());
		/*if (!sys::fs::exists(F))
			return None;*/

		//auto B = MemoryBuffer::getFile(F, -1, false);
		auto B = getObject(&M);
		if(!B)
			return None;
		/*if (!B)
			return createStringError(
					B.getError(),
					"Reading cached object '%s' failed with error code %d\n\n", F.c_str(),
					B.getError().value());
		*/
		std::cout << "Read cached object '%s'\n\n" << F.c_str();
		return std::forward<std::unique_ptr<MemoryBuffer>>(B);
	}

	Optional<std::string> getCacheFileName(StringRef ModID) const {

		StringRef Prefix = "file:";
		if (!ModID.startswith(Prefix))
			return None;

		std::string Name = Twine(Dir_ + ModID.substr(Prefix.size())).str();
		size_t DotPos = Name.rfind('.');
		if (DotPos != std::string::npos)
			Name.replace(DotPos, Name.size() - DotPos, ".o");

		return Name;
	}

	void setCacheModuleName(Module &M) const {
		if(!M.getName().startswith("file:"))
			M.setModuleIdentifier("file:" + M.getModuleIdentifier() + ".o");
	}


};

#endif
