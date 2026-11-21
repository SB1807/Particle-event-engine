#pragma once
#include <cstddef>
#include <cstdint>
#include <new>
#include <utility>


class MemoryPool {
public: 
	explicit MemoryPool(size_t capacity_bytes)
		: capacity_(capacity_bytes), offset_(0) {
		buffer_ = new std::byte[capacity_];
	}
	~MemoryPool() {
		delete[] buffer_;
	}

	MemoryPool(const MemoryPool&) = delete; 
	MemoryPool& operator =(const MemoryPool&) = delete; 


	void* allocate(size_t size, size_t alignment = __alignof (std::max_align_t)) {
		uintptr_t current_addr = reinterpret_cast<uintptr_t>(buffer_ + offset_);
		size_t padding = (alignment - (current_addr % alignment)) % alignment;
		
		
		if (offset_ + padding + size > capacity_) {
			throw std::bad_alloc();

		}

		void* ptr = buffer_ + offset_ + padding;
		offset_ += padding + size; 
		return ptr;

	}

	template <typename T, typename...Args >

	T* create(Args&&...args) {
		void* mem = allocate(sizeof(T), alignof(T));
		return new (mem) T(std::forward<Args>(args)...);
	}

	void reset() noexcept {
		offset_ = 0;
	}

	size_t used() const noexcept { return offset_; }
	size_t capacity() const noexcept { return capacity_; }

private : 
	std::byte* buffer_;
	size_t capacity_;
	size_t offset_;

};