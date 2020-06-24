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


struct pb {
	persistent_ptr<char[]> buf_;
	persistent_ptr<std::vector<std::byte>> bytes;
	p<bool> set;
	p<int> buf_size;
	p<char> pbuf[993];

};

typedef struct {
	uint8     e_ident[16];         /* Magic number and other info */
	uint16    e_type;              /* Object file type */
	uint16    e_machine;           /* Architecture */
	uint32    e_version;           /* Object file version */
	uint64    e_entry;             /* Entry point virtual address */
	uint64    e_phoff;             /* Program header table file offset */
	uint64    e_shoff;             /* Section header table file offset */
	uint32    e_flags;             /* Processor-specific flags */
	uint16    e_ehsize;            /* ELF header size in bytes */
	uint16    e_phentsize;         /* Program header table entry size */
	uint16    e_phnum;             /* Program header table entry count */
	uint16    e_shentsize;         /* Section header table entry size */
	uint16    e_shnum;             /* Section header table entry count */
	uint16    e_shstrndx;          /* Section header string table index */
} Elf64Hdr;


inline char *readHeaderi(char* mem, int size) {
	FILE *stream = fmemopen(mem, size, "r");
	Elf64Hdr header;
	std::cout << "Elf Header size: " << sizeof(Elf64Hdr) << std::endl;
	if(stream) {
		fread(&header, 1, sizeof(header), stream);
		std::cout << "\nHeader" << std::endl;
		std::cout << header.e_shentsize << std::endl;
	} else {
		std::cout << "Error :/" << std::endl;
	}
	return reinterpret_cast<char *>(&header);
}

class PJitObjectCache : public ObjectCache {
	using PObjCache = pb;
	char *LAYOUT = "QCACHE";
	struct PCache {
		persistent_ptr<PObjCache> cache;
	};

	pool<PCache> cache_pool_;
	std::string Dir_;
	public:
	PJitObjectCache(std::string Dir) : Dir_(Dir) {
		/*	path = "/mnt/pmem0/qengine/code";
			if(file_exists(path.c_str()) != 0) {
			std::cout << "Create pool" << std::endl;		
			} else {
			std::cout << "Exists" << std::endl;
			cache_pool_ = pool<PCache>::open(path.c_str(), LAYOUT);
		/*if(cache_pool_.root()->cache->set) {
		std::cout << "SET" << std::endl;
		} else {
		std::cout << "NOT SET" << std::endl;
		}
		} */

		if (!sys::fs::exists(Dir)) {
			std::cout << "Create new cache directory '%s'\n\n" << Dir.c_str();
			std::error_code EC = sys::fs::create_directories(Dir);
			if (EC) {
				std::cout <<
					"Creating new cache directory '%s' failed error code %d; Caching disabled\n\n" 
					<< Dir.c_str() << " " << EC.value();
			}
		}
	}

	void notifyObjectCompiled(const Module *M, MemoryBufferRef Obj) override {
		/*assert(M && "Caching requires module");
		  auto R = getCacheFileName(M->getModuleIdentifier());
		  if (!R.hasValue())
		  return;

		  std::string F = std::move(R.getValue());
		  if (auto EC = sys::fs::create_directories(sys::path::parent_path(F))) {
		  std::cout <<
		  "Writing cached object '%s' failed with error code %d\n\n" << F.c_str() << " " << EC.value();
		  return;
		  }

		  std::error_code EC;
		  raw_fd_ostream OS(F, EC, sys::fs::F_None);
		  if (EC) {
		  std::cout << "Writing cached object '%s' failed with error code %d\n\n" << F.c_str() << " " << EC.value();
		  return;
		  }

		  std::cout << "Write cached object '%s'\n\n" << F.c_str();

		  OS.write(Obj.getBufferStart(), Obj.getBufferSize());
		  OS.close();*/
		std::string path = "/mnt/pmem0/qengine/code";
		if(file_exists(path.c_str()) != 0) {
			std::cout << "Create pool" << std::endl;
			cache_pool_ = pool<PCache>::create(path.c_str(), LAYOUT, POOLSIZE, S_IRWXU);
		} else {
			std::cout << "Exists" << std::endl;	  
			cache_pool_ = pool<PCache>::open(path.c_str(), LAYOUT);
		}
		std::cout << "Persisting: " << M->getModuleIdentifier() << std::endl;
		auto pc = cache_pool_.root();
		/*transaction::run(cache_pool_, [&] {
		  pc->cache->insert(std::make_pair(M->getModuleIdentifier(), Obj.getBuffer().str()));					
		  auto module_id = pc->cache->find(M->getModuleIdentifier());
		  if(module_id != pc->cache->end()) {
		  std::cout << "Persisted! " << std::endl;
		  }
		  });*/
		std::cout << "Buffer size: " << std::string(Obj.getBuffer()).size() << std::endl;
		std::cout << "Buffer identifier: " << std::string(Obj.getBuffer()) << std::endl;
		auto b = new char[993];
		int i = 0;
		std::stringstream ss;

		for(auto it = Obj.getBufferStart(); it != Obj.getBufferEnd(); it++) {
			b[i] =  *it;
			i++;
			std::cout << b[i];
			ss << *it;
		}
		b[993] = '\0';
		readHeaderi(b, 992);
		std::cout << ss.str().c_str() << std::endl;
		transaction::run(cache_pool_, [&] {
				pc->cache = make_persistent<PObjCache>();
				auto buf = make_persistent<char[]>(993);
				auto bytes = make_persistent<std::vector<std::byte>>();
				pc->cache->buf_ = buf;
				char* data_ptr = pc->cache->buf_.get();
				auto str_ptr = ss.str().c_str();
				int i;
				for(auto it = Obj.getBufferStart(); it != Obj.getBufferEnd(); it++) {
				bytes->push_back(static_cast<std::byte>(*it));
				pc->cache->pbuf[i] = *it;
				i++;
				}
				std::memcpy(data_ptr, b, 993);
				//pmem_memcpy(data_ptr, b, 992, PMEM_F_MEM_WB);
				//std::memset(data_ptr, 'a', 992);
				//pc->cache->buf_ = buf;
				pc->cache->buf_size = 993;
				pc->cache->set = true;		
				pc->cache->bytes = bytes;
				//pc->insert(std::make_pair(M->getModuleIdentifier(), pbuf));
				//strncpy(pbuf.get(), Obj.getBufferStart(), Obj.getBufferSize());
				});
	}

	std::unique_ptr<MemoryBuffer> getObject(const Module *M) override {
		assert(M && "Lookup requires module");
		std::cout << "Search obj for " << M->getModuleIdentifier() << std::endl;
		/*auto R = getCachedObject(*M);
		  if (!R) {
		  logAllUnhandledErrors(R.takeError(), dbgs(), "SimpleObjectCache: ");
		  return nullptr; // Error
		  }

		  if (!R->hasValue())
		  return nullptr; // No cache entry

		  return std::forward<std::unique_ptr<MemoryBuffer>>(R->getValue());*/
		std::string path = "/mnt/pmem0/qengine/code";
		if(file_exists(path.c_str()) != 0) {
			return nullptr;
			//std::cout << "Create pool1" << std::endl;
			//cache_pool_ = pool<PCache>::create(path.c_str(), LAYOUT, POOLSIZE, S_IRWXU);
		} else {
			std::cout << "Exists1" << std::endl;
			cache_pool_ = pool<PCache>::open(path.c_str(), LAYOUT);
		}

		auto pc = cache_pool_.root();
		/*auto module_id = pc->cache->find(M->getModuleIdentifier());
		  if(module_id == pc->cache->end()) {
		  std::cout << "No object for " << M->getModuleIdentifier() << " in cache. Compiling" << std::endl;
		  return nullptr;
		  }
		  std::cout << "Object for " << M->getModuleIdentifier() << " loaded from cache" << std::endl;*/
		//auto I = pc->find(M->getModuleIdentifier());
		std::unique_ptr<MemoryBuffer> ret;
		//std::cout << *pc->cache->test_.get() << std::endl;
		auto c = new char[992];
		//transaction::run(cache_pool_, [&] {
				if(pc->cache->set.get_ro()) {
				std::cout << "found " << std::endl;
				//std::cout << pc->cache->buf_ << std::endl;	
				//std::cout << "Loaded cache size: " << acc->second.size() << std::endl;
				//auto c = new char[992];
				//strncpy(c, acc->second.get(), 992);
				//std::cout << "C:" << c << std::endl;
				auto buf = pc->cache->buf_.get();
				//auto bytes = pc->cache->bytes.get();
				//char *cbuf = new char[993];
				//std::memcpy(cbuf, buf, 993);
				//auto hdr = readHeaderi(cbuf, 992);
				//std::memcpy(cbuf, hdr, sizeof(Elf64Hdr));
				int i = 0;
				//for(auto &byte : *bytes) {
				//	cbuf[i] = (char)byte;	
				//	i++;
				//}
				//std::cout << std::string(buf, 993) << std::endl;
				ret = MemoryBuffer::getMemBufferCopy(std::string(buf, 993));
				} else {
				std::cout << "Not found" << std::endl;
				ret =  nullptr;
				};
		std::cout << c;
		return ret;
	}

	Expected<Optional<std::unique_ptr<MemoryBuffer>>> getCachedObject(const Module &M) const {
		auto R = getCacheFileName(M.getModuleIdentifier());
		if (!R.hasValue())
			return None;

		std::string F = std::move(R.getValue());
		if (!sys::fs::exists(F))
			return None;

		auto B = MemoryBuffer::getFile(F, -1, false);
		if (!B)
			return createStringError(
					B.getError(),
					"Reading cached object '%s' failed with error code %d\n\n", F.c_str(),
					B.getError().value());

		std::cout << "Read cached object '%s'\n\n" << F.c_str();
		return std::forward<std::unique_ptr<MemoryBuffer>>(*B);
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
