/*
   +----------------------------------------------------------------------+
   | Zend Engine                                                          |
   +----------------------------------------------------------------------+
   | Copyright © Zend Technologies Ltd., a subsidiary company of          |
   |     Perforce Software, Inc., and Contributors.                       |
   +----------------------------------------------------------------------+
   | This source file is subject to the Modified BSD License that is      |
   | bundled with this package in the file LICENSE, and is available      |
   | through the World Wide Web at <https://www.php.net/license/>.        |
   |                                                                      |
   | SPDX-License-Identifier: BSD-3-Clause                                |
   +----------------------------------------------------------------------+
   | Authors: Andi Gutmans <andi@php.net>                                 |
   |          Zeev Suraski <zeev@php.net>                                 |
   +----------------------------------------------------------------------+
*/

#ifndef MODULES_H
#define MODULES_H

#include "zend.h"
#include "zend_compile.h"
#include "zend_build.h"

#define INIT_FUNC_ARGS		zend_module_type type, int module_number
#define INIT_FUNC_ARGS_PASSTHRU	type, module_number
#define SHUTDOWN_FUNC_ARGS	zend_module_type type, int module_number
#define SHUTDOWN_FUNC_ARGS_PASSTHRU type, module_number
#define ZEND_MODULE_INFO_FUNC_ARGS zend_module_entry *zend_module
#define ZEND_MODULE_INFO_FUNC_ARGS_PASSTHRU zend_module

#define ZEND_MODULE_API_NO 20261113
#ifdef ZTS
#define USING_ZTS 1
#else
#define USING_ZTS 0
#endif

#define STANDARD_MODULE_HEADER_EX \
	.size = sizeof(zend_module_entry), \
	.zend_api = ZEND_MODULE_API_NO, \
	.zend_debug = ZEND_DEBUG, \
	.zts = USING_ZTS

#define STANDARD_MODULE_HEADER \
	STANDARD_MODULE_HEADER_EX, \
	.ini_entry = NULL, \
	.deps = NULL

#define ZE2_STANDARD_MODULE_HEADER \
	STANDARD_MODULE_HEADER_EX, \
	.ini_entry = ini_entries, \
	.deps = NULL

#define ZEND_MODULE_BUILD_ID "API" ZEND_TOSTR(ZEND_MODULE_API_NO) ZEND_BUILD_TS ZEND_BUILD_DEBUG ZEND_BUILD_SYSTEM ZEND_BUILD_EXTRA

#define STANDARD_MODULE_PROPERTIES_EX \
	.module_started = false, \
	.type = 0, \
	.handle = NULL, \
	.module_number = 0, \
	.build_id = ZEND_MODULE_BUILD_ID

#ifdef ZTS
# define GLOBALS_PTR_INITIALIZER(nts, zts) .globals_id_ptr = zts
#else
# define GLOBALS_PTR_INITIALIZER(nts, zts) .globals_ptr = nts
#endif

#define _ZEND_REQUEST_GLOBALS(module_name) \
	.request_globals_offset = offsetof(zend_##module_name##_globals, ___begin_request_globals), \
	.request_globals_size = sizeof(zend_##module_name##_globals) - offsetof(zend_##module_name##_globals, ___begin_request_globals)

#define NO_MODULE_GLOBALS \
	.globals_size = 0, \
	GLOBALS_PTR_INITIALIZER(NULL, NULL), \
	.request_globals_offset = 0, \
	.request_globals_size = 0, \
	.globals_ctor = NULL, \
	.globals_dtor = NULL

# define _ZEND_MODULE_GLOBALS(module_name) \
	.globals_size = sizeof(zend_##module_name##_globals), \
	GLOBALS_PTR_INITIALIZER(&module_name##_globals, &module_name##_globals_id)

#define ZEND_MODULE_GLOBALS(module_name) \
	_ZEND_MODULE_GLOBALS(module_name), \
	.request_globals_offset = 0, \
	.request_globals_size = 0

#define ZEND_MODULE_GLOBALS_EX(module_name) \
	_ZEND_MODULE_GLOBALS(module_name), \
	_ZEND_REQUEST_GLOBALS(module_name)

#ifdef ZTS
# define ZEND_STATIC_MODULE_GLOBALS(module_name) \
	_ZEND_MODULE_GLOBALS(module_name), \
	.globals_tls_addr = module_name##_globals_tls_addr, \
	.request_globals_offset = 0, \
	.request_globals_size = 0
# define ZEND_STATIC_MODULE_GLOBALS_EX(module_name) \
	_ZEND_MODULE_GLOBALS(module_name), \
	.globals_tls_addr = module_name##_globals_tls_addr, \
	_ZEND_REQUEST_GLOBALS(module_name)
#else
# define ZEND_STATIC_MODULE_GLOBALS ZEND_MODULE_GLOBALS
# define ZEND_STATIC_MODULE_GLOBALS_EX ZEND_MODULE_GLOBALS_EX
#endif

#define STANDARD_MODULE_PROPERTIES \
	NO_MODULE_GLOBALS, \
	.post_deactivate_func = NULL, \
	STANDARD_MODULE_PROPERTIES_EX

/* Used as a value or struct initializer */
#define NO_VERSION_YET NULL

C23_ENUM(zend_module_type, uint8_t) {
	MODULE_PERSISTENT = 1,
	MODULE_TEMPORARY  = 2,
};

struct _zend_ini_entry;
typedef struct _zend_module_entry zend_module_entry;
typedef struct _zend_module_dep zend_module_dep;

struct _zend_module_entry {
	unsigned short size;
	unsigned int zend_api;
	bool zend_debug;
	bool zts;
	const struct _zend_ini_entry *ini_entry;
	const struct _zend_module_dep *deps;
	const char *name;
	const struct _zend_function_entry *functions;
	zend_result (*module_startup_func)(INIT_FUNC_ARGS);
	zend_result (*module_shutdown_func)(SHUTDOWN_FUNC_ARGS);
	zend_result (*request_startup_func)(INIT_FUNC_ARGS);
	zend_result (*request_shutdown_func)(SHUTDOWN_FUNC_ARGS);
	void (*info_func)(ZEND_MODULE_INFO_FUNC_ARGS);
	const char *version;
	size_t globals_size;
#ifdef ZTS
	ts_rsrc_id* globals_id_ptr;
	/* Only used in statically linked modules. */
	void *(*globals_tls_addr)(void);
#else
	void* globals_ptr;
	/* Keep build_id at the same offset between NTS and ZTS */
	void *(*_unused_padding)(void);
#endif
	size_t request_globals_offset;
	size_t request_globals_size;
	void (*globals_ctor)(void *global);
	void (*globals_dtor)(void *global);
	zend_result (*post_deactivate_func)(void);
	void (*child_init_func)(void);
	bool module_started;
	zend_module_type type;
	void *handle;
	int module_number;
	const char *build_id;
};

C23_ENUM(zend_module_dependency_type, uint8_t) {
	MODULE_DEP_REQUIRED	 = 1,
	MODULE_DEP_CONFLICTS = 2,
	MODULE_DEP_OPTIONAL	 = 3,
};

#define ZEND_MOD_REQUIRED_EX(name, rel, ver)	{ name, rel, ver, MODULE_DEP_REQUIRED  },
#define ZEND_MOD_CONFLICTS_EX(name, rel, ver)	{ name, rel, ver, MODULE_DEP_CONFLICTS },
#define ZEND_MOD_OPTIONAL_EX(name, rel, ver)	{ name, rel, ver, MODULE_DEP_OPTIONAL  },

#define ZEND_MOD_REQUIRED(name)		ZEND_MOD_REQUIRED_EX(name, NULL, NULL)
#define ZEND_MOD_CONFLICTS(name)	ZEND_MOD_CONFLICTS_EX(name, NULL, NULL)
#define ZEND_MOD_OPTIONAL(name)		ZEND_MOD_OPTIONAL_EX(name, NULL, NULL)

#define ZEND_MOD_END { NULL, NULL, NULL, 0 }

struct _zend_module_dep {
	const char *name;		/* module name */
	const char *rel;		/* version relationship: NULL (exists), lt|le|eq|ge|gt (to given version) */
	const char *version;	/* version */
	zend_module_dependency_type type; /* dependency type */
};

BEGIN_EXTERN_C()
extern ZEND_API HashTable module_registry;

void module_destructor(zend_module_entry *module);
int module_registry_request_startup(zend_module_entry *module);
void module_registry_unload(const zend_module_entry *module);
END_EXTERN_C()

#endif
