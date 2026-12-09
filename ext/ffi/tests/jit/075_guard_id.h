#define FFI_SCOPE "JIT_GUARD"

typedef struct {
	int32_t a;
	int32_t b;
} jit_guard_ab;

typedef struct {
	int32_t b;
	int32_t a;
} jit_guard_ba;
