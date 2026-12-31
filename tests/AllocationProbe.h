#pragma once
// Include in one translation unit per standalone test executable.
#include <cstdlib>
#include <new>
#include <malloc.h>
static thread_local bool checking=false;
static thread_local unsigned allocations=0;
void* operator new(std::size_t n) {
    if(checking) ++allocations;
    if(auto p=std::malloc(n?n:1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) {return ::operator new(n);}
void operator delete(void* p) noexcept {std::free(p);}
void operator delete[](void* p) noexcept {std::free(p);}
void operator delete(void* p,std::size_t) noexcept {std::free(p);}
void operator delete[](void* p,std::size_t) noexcept {std::free(p);}
void* operator new(std::size_t n,std::align_val_t a) {
    if(checking) ++allocations;
#ifdef _MSC_VER
    auto p=_aligned_malloc(n,size_t(a));
#else
    auto p=std::aligned_alloc(size_t(a),(n+size_t(a)-1)/size_t(a)*size_t(a));
#endif
    if(p) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n,std::align_val_t a) {return ::operator new(n,a);}
void operator delete(void* p,std::align_val_t) noexcept {
#ifdef _MSC_VER
    _aligned_free(p);
#else
    std::free(p);
#endif
}
void operator delete[](void* p,std::align_val_t a) noexcept {::operator delete(p,a);}
void operator delete(void* p,std::size_t,std::align_val_t a) noexcept {::operator delete(p,a);}
void operator delete[](void* p,std::size_t,std::align_val_t a) noexcept {::operator delete(p,a);}
