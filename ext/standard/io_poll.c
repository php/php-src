/*
   +----------------------------------------------------------------------+
   | Copyright (c) The PHP Group                                          |
   +----------------------------------------------------------------------+
   | This source file is subject to the Modified BSD License that is      |
   | bundled with this package in the file LICENSE, and is available      |
   | through the World Wide Web at <https://www.php.net/license/>.        |
   |                                                                      |
   | SPDX-License-Identifier: BSD-3-Clause                                |
   +----------------------------------------------------------------------+
   | Author: Jakub Zelenka <bukka@php.net>                                |
   +----------------------------------------------------------------------+
*/

#include "php.h"
#include "zend_enum.h"
#include "zend_exceptions.h"
#include "php_main.h"
#include "php_network.h"
#include "php_poll.h"
#include "io_poll.h"
#include "io_poll_arginfo.h"
#include "io_poll_decl.h"
#include "ext/date/php_time.h"

/* Class entries */
static zend_class_entry *php_io_poll_backend_class_entry;
static zend_class_entry *php_io_poll_event_class_entry;
static zend_class_entry *php_io_poll_context_class_entry;
static zend_class_entry *php_io_poll_watcher_class_entry;
static zend_class_entry *php_io_poll_handle_class_entry;
static zend_class_entry *php_io_exception_class_entry;
static zend_class_entry *php_io_poll_exception_class_entry;
static zend_class_entry *php_io_poll_failed_backend_unavailable_class_entry;
static zend_class_entry *php_io_poll_failed_operation_class_entry;
static zend_class_entry *php_io_poll_failed_context_init_class_entry;
static zend_class_entry *php_io_poll_failed_handle_add_class_entry;
static zend_class_entry *php_io_poll_failed_watcher_mod_class_entry;
static zend_class_entry *php_io_poll_failed_wait_class_entry;
static zend_class_entry *php_io_poll_inactive_watcher_class_entry;
static zend_class_entry *php_io_poll_handle_already_watched_class_entry;
static zend_class_entry *php_io_poll_invalid_handle_class_entry;
static zend_class_entry *php_stream_poll_handle_class_entry;

/* Object handlers */
static zend_object_handlers php_io_poll_context_object_handlers;
static zend_object_handlers php_io_poll_watcher_object_handlers;
static zend_object_handlers php_io_poll_handle_object_handlers;

typedef struct php_io_poll_context_object php_io_poll_context_object;

/* Watcher object structure */
typedef struct php_io_poll_watcher_object {
	php_poll_handle_object *handle;
	uint32_t watched_events;
	uint32_t triggered_events;
	zval data;
	bool active;
	bool closed; /* Deactivated because its stream was closed */
	bool disarmed; /* Fired one-shot, until modifyEvents() */
	bool reported; /* Reported from its buffer by the running wait() */
	const php_poll_handle_ext_ops *ext_ops;
	php_io_poll_context_object *context; /* Back reference to Context object */
	php_socket_t fd; /* Registered fd, SOCK_ERR when inactive */
	php_stream *stream; /* Watched stream, NULL when not registered in its watcher list */
	zend_object std;
} php_io_poll_watcher_object;

/* Context object structure */
struct php_io_poll_context_object {
	php_poll_ctx *ctx;
	HashTable *watchers; /* Maps fd -> watcher object */
	bool buffered_readers; /* Some watcher can report buffered data */
	uint32_t genid;
	zend_object std;
};

/* Stream poll handle specific data */
typedef struct php_stream_poll_handle_data {
	zend_resource *res;
} php_stream_poll_handle_data;

/* Accessor macros */
#define PHP_POLL_CONTEXT_OBJ_FROM_ZOBJ(_obj) ZEND_CONTAINER_OF(_obj, php_io_poll_context_object, std)

#define PHP_POLL_WATCHER_OBJ_FROM_ZOBJ(_obj) ZEND_CONTAINER_OF(_obj, php_io_poll_watcher_object, std)

#define PHP_POLL_WATCHER_OBJ_FROM_ZV(_zv) PHP_POLL_WATCHER_OBJ_FROM_ZOBJ(Z_OBJ_P(_zv))
#define PHP_POLL_CONTEXT_OBJ_FROM_ZV(_zv) PHP_POLL_CONTEXT_OBJ_FROM_ZOBJ(Z_OBJ_P(_zv))

/* Helper to throw failed operation exceptions with error code */
static inline void php_io_poll_throw_failed_operation(
		zend_class_entry *ce, const char *message, php_poll_error error)
{
	zend_throw_exception(ce, message, (zend_long) error);
}

/* Event enum to bit mask mapping */
static uint32_t php_io_poll_event_enum_to_bit(zend_object *event_enum)
{
	return 1 << (zend_enum_fetch_case_id(event_enum) - 1);
}

static uint32_t php_io_poll_event_enums_to_events(zval *event_enums)
{
	HashTable *ht;
	uint32_t events = 0;

	if (Z_TYPE_P(event_enums) != IS_ARRAY) {
		return 0;
	}

	ht = Z_ARRVAL_P(event_enums);

	ZEND_HASH_FOREACH_VAL(ht, zval *entry) {
		if (Z_TYPE_P(entry) != IS_OBJECT
				|| !instanceof_function(Z_OBJCE_P(entry), php_io_poll_event_class_entry)) {
			return 0;
		}
		events |= php_io_poll_event_enum_to_bit(Z_OBJ_P(entry));
	}
	ZEND_HASH_FOREACH_END();

	return events;
}

static zend_result php_io_poll_events_to_event_enums(uint32_t events, zval *event_enums)
{
	zval enum_case;

	array_init(event_enums);

	if (events & PHP_POLL_READ) {
		ZVAL_OBJ_COPY(&enum_case, zend_enum_get_case_by_id(php_io_poll_event_class_entry, ZEND_ENUM_Io_Poll_Event_Read));
		add_next_index_zval(event_enums, &enum_case);
	}
	if (events & PHP_POLL_WRITE) {
		ZVAL_OBJ_COPY(&enum_case, zend_enum_get_case_by_id(php_io_poll_event_class_entry, ZEND_ENUM_Io_Poll_Event_Write));
		add_next_index_zval(event_enums, &enum_case);
	}
	if (events & PHP_POLL_ERROR) {
		ZVAL_OBJ_COPY(&enum_case, zend_enum_get_case_by_id(php_io_poll_event_class_entry, ZEND_ENUM_Io_Poll_Event_Error));
		add_next_index_zval(event_enums, &enum_case);
	}
	if (events & PHP_POLL_HUP) {
		ZVAL_OBJ_COPY(&enum_case, zend_enum_get_case_by_id(php_io_poll_event_class_entry, ZEND_ENUM_Io_Poll_Event_HangUp));
		add_next_index_zval(event_enums, &enum_case);
	}
	if (events & PHP_POLL_RDHUP) {
		ZVAL_OBJ_COPY(&enum_case, zend_enum_get_case_by_id(php_io_poll_event_class_entry, ZEND_ENUM_Io_Poll_Event_ReadHangUp));
		add_next_index_zval(event_enums, &enum_case);
	}
	if (events & PHP_POLL_ONESHOT) {
		ZVAL_OBJ_COPY(&enum_case, zend_enum_get_case_by_id(php_io_poll_event_class_entry, ZEND_ENUM_Io_Poll_Event_OneShot));
		add_next_index_zval(event_enums, &enum_case);
	}
	if (events & PHP_POLL_ET) {
		ZVAL_OBJ_COPY(&enum_case, zend_enum_get_case_by_id(php_io_poll_event_class_entry, ZEND_ENUM_Io_Poll_Event_EdgeTriggered));
		add_next_index_zval(event_enums, &enum_case);
	}

	return SUCCESS;
}

/* Backend enum name to backend type mapping */
static php_poll_backend_type php_io_poll_backend_enum_to_type(zend_object *backend_enum)
{
	return zend_enum_fetch_case_id(backend_enum) - 2;
}

static const char *php_io_poll_backend_type_to_name(php_poll_backend_type type)
{
	switch (type) {
		case PHP_POLL_BACKEND_POLL:
			return "Poll";
		case PHP_POLL_BACKEND_EPOLL:
			return "Epoll";
		case PHP_POLL_BACKEND_KQUEUE:
			return "Kqueue";
		case PHP_POLL_BACKEND_EVENTPORT:
			return "EventPorts";
		case PHP_POLL_BACKEND_WSAPOLL:
			return "WSAPoll";
		case PHP_POLL_BACKEND_AUTO:
		default:
			return "Auto";
	}
}

/* Stream Poll Handle Implementation */

/* The stream is resolved from the resource on every use: fclose() frees the stream
 * while the resource, which the handle holds a reference to, stays as a closed one. */
static php_stream *php_stream_poll_handle_get_stream(php_poll_handle_object *handle)
{
	php_stream_poll_handle_data *data = handle->handle_data;

	if (!data) {
		return NULL;
	}

	return zend_fetch_resource2(data->res, NULL, php_file_le_stream(), php_file_le_pstream());
}

static php_socket_t php_stream_poll_handle_get_fd(php_poll_handle_object *handle)
{
	php_stream *stream = php_stream_poll_handle_get_stream(handle);
	php_socket_t fd;

	if (!stream) {
		return SOCK_ERR;
	}

	if (php_stream_cast(stream, PHP_STREAM_AS_FD_FOR_POLL | PHP_STREAM_CAST_INTERNAL,
				(void *) &fd, 1)
					!= SUCCESS
			|| fd == -1) {
		return SOCK_ERR;
	}

	return fd;
}

static int php_stream_poll_handle_is_valid(php_poll_handle_object *handle)
{
	php_stream *stream = php_stream_poll_handle_get_stream(handle);
	return stream && !php_stream_eof(stream);
}

static void php_stream_poll_handle_cleanup(php_poll_handle_object *handle)
{
	php_stream_poll_handle_data *data = handle->handle_data;
	if (data) {
		if (data->res) {
			zend_list_delete(data->res);
		}
		efree(data);
		handle->handle_data = NULL;
	}
}

static php_poll_handle_ops php_stream_poll_handle_ops = {
	.get_fd = php_stream_poll_handle_get_fd,
	.is_valid = php_stream_poll_handle_is_valid,
	.cleanup = php_stream_poll_handle_cleanup
};

/* The stream buffer only, without any IO */
static bool php_stream_poll_handle_has_buffered_data(php_poll_handle_object *handle)
{
	php_stream *stream = php_stream_poll_handle_get_stream(handle);
	return stream && stream->writepos > stream->readpos;
}

static const php_poll_handle_ext_ops php_stream_poll_handle_ext_ops = {
	.has_buffered_data = php_stream_poll_handle_has_buffered_data
};

/* Handle interface internal only */
static int php_stream_poll_handle_implement_interface(zend_class_entry *interface, zend_class_entry *implementor)
{
	if (implementor->type == ZEND_USER_CLASS) {
		zend_error_noreturn(E_ERROR, "Io\\Poll\\Handle cannot be implemented by user classes");
		return FAILURE;
	}

	return SUCCESS;
}

/* Object Creation Functions */

static zend_object *php_stream_poll_handle_create_object(zend_class_entry *ce)
{
	php_poll_handle_object *intern = php_poll_handle_object_create(
			sizeof(php_poll_handle_object), ce, &php_stream_poll_handle_ops);
	return &intern->std;
}

static zend_object *php_io_poll_watcher_create_object(zend_class_entry *ce)
{
	php_io_poll_watcher_object *intern = zend_object_alloc(sizeof(php_io_poll_watcher_object), ce);

	zend_object_std_init(&intern->std, ce);
	object_properties_init(&intern->std, ce);

	intern->handle = NULL;
	intern->watched_events = 0;
	intern->triggered_events = 0;
	intern->active = false;
	intern->closed = false;
	intern->disarmed = false;
	intern->reported = false;
	intern->ext_ops = NULL;
	intern->context = NULL;
	intern->fd = SOCK_ERR;
	intern->stream = NULL;
	ZVAL_NULL(&intern->data);

	return &intern->std;
}

static zend_object *php_io_poll_context_create_object(zend_class_entry *ce)
{
	php_io_poll_context_object *intern = zend_object_alloc(sizeof(php_io_poll_context_object), ce);

	zend_object_std_init(&intern->std, ce);
	object_properties_init(&intern->std, ce);

	intern->ctx = NULL;
	intern->watchers = NULL;
	intern->buffered_readers = false;

	return &intern->std;
}

/* Watcher registration helpers */

static zend_always_inline zend_ulong php_io_poll_compute_ptr_key(void *ptr)
{
	zend_ulong key = (zend_ulong) (uintptr_t) ptr;
	return (key >> 3) | (key << ((sizeof(key) * 8) - 3));
}

/* Level Read watcher whose handle can have buffered data */
static zend_always_inline bool php_io_poll_watcher_reads_buffered(php_io_poll_watcher_object *watcher)
{
	return watcher->ext_ops && watcher->ext_ops->has_buffered_data
			&& (watcher->watched_events & (PHP_POLL_READ | PHP_POLL_ET)) == PHP_POLL_READ;
}

static zend_always_inline void php_io_poll_watcher_deactivate(php_io_poll_watcher_object *watcher)
{
	watcher->active = false;
	watcher->context = NULL;
	watcher->fd = SOCK_ERR;
}

static void php_io_poll_stream_watch(php_stream *stream, php_io_poll_watcher_object *watcher)
{
	if (!stream->poll_watchers) {
		stream->poll_watchers = pemalloc(sizeof(HashTable), stream->is_persistent);
		zend_hash_init(stream->poll_watchers, 4, NULL, NULL, stream->is_persistent);
	}

	zval zv;
	ZVAL_PTR(&zv, watcher);
	zend_hash_index_add_new(stream->poll_watchers, php_io_poll_compute_ptr_key(watcher), &zv);
	watcher->stream = stream;
}

static void php_io_poll_stream_unwatch(php_io_poll_watcher_object *watcher)
{
	php_stream *stream = watcher->stream;

	if (!stream) {
		return;
	}
	watcher->stream = NULL;

	zend_hash_index_del(stream->poll_watchers, php_io_poll_compute_ptr_key(watcher));
	if (zend_hash_num_elements(stream->poll_watchers) == 0) {
		zend_hash_destroy(stream->poll_watchers);
		pefree(stream->poll_watchers, stream->is_persistent);
		stream->poll_watchers = NULL;
	}
}

static php_poll_error php_io_poll_context_rebuild_after_fork(php_io_poll_context_object *context)
{
	uint32_t genid = php_child_generate();

	if (EXPECTED(context->genid == genid)) {
		return PHP_POLL_ERR_NONE;
	}

	php_poll_ctx *ctx = php_poll_create(php_poll_get_backend_type(context->ctx), 0);
	if (!ctx) {
		return PHP_POLL_ERR_SYSTEM;
	}
	if (php_poll_init(ctx) != SUCCESS) {
		goto failure;
	}

	ZEND_HASH_FOREACH_VAL(context->watchers, zval *zv) {
		php_io_poll_watcher_object *watcher = PHP_POLL_WATCHER_OBJ_FROM_ZV(zv);
		if (!watcher->disarmed
				&& php_poll_add(ctx, (int) watcher->fd, watcher->watched_events, watcher) != SUCCESS) {
			goto failure;
		}
	} ZEND_HASH_FOREACH_END();

	php_poll_destroy(context->ctx);
	context->ctx = ctx;
	context->genid = genid;

	return PHP_POLL_ERR_NONE;

failure:;
	php_poll_error err = php_poll_get_error(ctx);
	php_poll_destroy(ctx);
	return err != PHP_POLL_ERR_NONE ? err : PHP_POLL_ERR_SYSTEM;
}

static bool php_io_poll_context_rebuild_after_fork_or_throw(php_io_poll_context_object *context)
{
	php_poll_error err = php_io_poll_context_rebuild_after_fork(context);

	if (EXPECTED(err == PHP_POLL_ERR_NONE)) {
		return true;
	}

	php_io_poll_throw_failed_operation(php_io_poll_failed_context_init_class_entry,
			"Failed to initialize polling context", err);
	return false;
}

static void php_io_poll_context_retire_watcher(
		php_io_poll_context_object *context, php_io_poll_watcher_object *watcher)
{
	php_socket_t fd = watcher->fd;

	if (php_io_poll_context_rebuild_after_fork(context) == PHP_POLL_ERR_NONE) {
		php_poll_remove(context->ctx, (int) fd);
	}
	php_io_poll_stream_unwatch(watcher);
	php_io_poll_watcher_deactivate(watcher);
	zend_hash_index_del(context->watchers, (zend_ulong) fd);
}

/* Called from php_stream_free() while the fd is still open */
PHPAPI void php_io_poll_stream_notify_close(php_stream *stream)
{
	HashTable *watchers = stream->poll_watchers;
	stream->poll_watchers = NULL;

	ZEND_HASH_FOREACH_VAL(watchers, zval *zv) {
		php_io_poll_watcher_object *watcher = Z_PTR_P(zv);
		watcher->stream = NULL;
		watcher->closed = true;
		if (watcher->context) {
			php_io_poll_context_retire_watcher(watcher->context, watcher);
		}
	} ZEND_HASH_FOREACH_END();

	zend_hash_destroy(watchers);
	pefree(watchers, stream->is_persistent);
}

/* Object Destruction Functions */

static void php_io_poll_watcher_free_object(zend_object *obj)
{
	php_io_poll_watcher_object *intern = PHP_POLL_WATCHER_OBJ_FROM_ZOBJ(obj);

	php_io_poll_stream_unwatch(intern);
	zval_ptr_dtor(&intern->data);

	if (intern->handle) {
		OBJ_RELEASE(&intern->handle->std);
	}

	zend_object_std_dtor(&intern->std);
}

static void php_io_poll_context_free_object(zend_object *obj)
{
	php_io_poll_context_object *intern = PHP_POLL_CONTEXT_OBJ_FROM_ZOBJ(obj);

	if (intern->watchers) {
		ZEND_HASH_FOREACH_VAL(intern->watchers, zval *zv) {
			php_io_poll_watcher_object *watcher = PHP_POLL_WATCHER_OBJ_FROM_ZOBJ(Z_OBJ_P(zv));
			php_io_poll_stream_unwatch(watcher);
			php_io_poll_watcher_deactivate(watcher);
		} ZEND_HASH_FOREACH_END();
	}

	if (intern->ctx) {
		php_poll_destroy(intern->ctx);
	}

	if (intern->watchers) {
		zend_hash_destroy(intern->watchers);
		efree(intern->watchers);
	}

	zend_object_std_dtor(&intern->std);
}

static HashTable *php_io_poll_watcher_get_gc(zend_object *obj, zval **table, int *n)
{
	php_io_poll_watcher_object *intern = PHP_POLL_WATCHER_OBJ_FROM_ZOBJ(obj);
	zend_get_gc_buffer *gc_buffer = zend_get_gc_buffer_create();

	zend_get_gc_buffer_add_zval(gc_buffer, &intern->data);
	if (intern->handle) {
		zend_get_gc_buffer_add_obj(gc_buffer, &intern->handle->std);
	}

	zend_get_gc_buffer_use(gc_buffer, table, n);
	return NULL;
}

static HashTable *php_io_poll_context_get_gc(zend_object *obj, zval **table, int *n)
{
	php_io_poll_context_object *intern = PHP_POLL_CONTEXT_OBJ_FROM_ZOBJ(obj);
	zend_get_gc_buffer *gc_buffer = zend_get_gc_buffer_create();

	if (intern->watchers) {
		ZEND_HASH_FOREACH_VAL(intern->watchers, zval *zv) {
			zend_get_gc_buffer_add_zval(gc_buffer, zv);
		} ZEND_HASH_FOREACH_END();
	}

	zend_get_gc_buffer_use(gc_buffer, table, n);
	return NULL;
}

/* Utility functions */

static zend_result php_io_poll_watcher_modify_events(
		php_io_poll_watcher_object *watcher, uint32_t events)
{
	if (!watcher->active || !watcher->context) {
		zend_throw_exception(
				php_io_poll_inactive_watcher_class_entry, "Cannot modify inactive watcher", 0);
		return FAILURE;
	}

	if (!php_io_poll_context_rebuild_after_fork_or_throw(watcher->context)) {
		return FAILURE;
	}

	/* Re-add if the backend dropped a fired one-shot registration */
	php_poll_ctx *poll_ctx = watcher->context->ctx;
	int fd = (int) watcher->fd;
	if (php_poll_modify(poll_ctx, fd, events, watcher) != SUCCESS
			&& (php_poll_get_error(poll_ctx) != PHP_POLL_ERR_NOTFOUND
					|| php_poll_add(poll_ctx, fd, events, watcher) != SUCCESS)) {
		php_poll_error err = php_poll_get_error(poll_ctx);
		php_io_poll_throw_failed_operation(php_io_poll_failed_watcher_mod_class_entry,
				"Failed to modify watcher in polling system", err);
		return FAILURE;
	}

	/* Update watcher state */
	watcher->watched_events = events;
	watcher->disarmed = false;
	if (php_io_poll_watcher_reads_buffered(watcher)) {
		watcher->context->buffered_readers = true;
	}

	return SUCCESS;
}

static zend_result php_io_poll_watcher_modify_data(php_io_poll_watcher_object *watcher, zval *data)
{
	if (!watcher->active) {
		zend_throw_exception(
				php_io_poll_inactive_watcher_class_entry, "Cannot modify inactive watcher", 0);
		return FAILURE;
	}

	/* Update user data */
	zval_ptr_dtor(&watcher->data);
	ZVAL_COPY(&watcher->data, data);

	return SUCCESS;
}

/* PHP Method Implementations */

PHP_METHOD(Io_Poll_Backend, getAvailableBackends)
{
	ZEND_PARSE_PARAMETERS_NONE();

	array_init(return_value);

	/* Check each backend type for availability */
	php_poll_backend_type backends[] = {PHP_POLL_BACKEND_POLL, PHP_POLL_BACKEND_EPOLL,
			PHP_POLL_BACKEND_KQUEUE, PHP_POLL_BACKEND_EVENTPORT, PHP_POLL_BACKEND_WSAPOLL};

	for (size_t i = 0; i < sizeof(backends) / sizeof(backends[0]); i++) {
		if (php_poll_is_backend_available(backends[i])) {
			const char *name = php_io_poll_backend_type_to_name(backends[i]);
			zval enum_case;
			ZVAL_OBJ_COPY(&enum_case, zend_enum_get_case_cstr(php_io_poll_backend_class_entry, name));
			add_next_index_zval(return_value, &enum_case);
		}
	}
}

PHP_METHOD(Io_Poll_Backend, isAvailable)
{
	ZEND_PARSE_PARAMETERS_NONE();

	zend_object *enum_obj = Z_OBJ_P(ZEND_THIS);
	php_poll_backend_type type = php_io_poll_backend_enum_to_type(enum_obj);

	RETURN_BOOL(php_poll_is_backend_available(type));
}

PHP_METHOD(Io_Poll_Backend, supportsEdgeTriggering)
{
	ZEND_PARSE_PARAMETERS_NONE();

	zend_object *enum_obj = Z_OBJ_P(ZEND_THIS);
	php_poll_backend_type type = php_io_poll_backend_enum_to_type(enum_obj);

	RETURN_BOOL(php_poll_backend_supports_edge_triggering(type));
}

PHP_METHOD(StreamPollHandle, __construct)
{
	php_stream *stream;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		PHP_Z_PARAM_STREAM(stream)
	ZEND_PARSE_PARAMETERS_END();

	php_poll_handle_object *intern = PHP_POLL_HANDLE_OBJ_FROM_ZV(getThis());

	if (intern->handle_data) {
		zend_throw_error(NULL, "StreamPollHandle object is already constructed");
		RETURN_THROWS();
	}

	/* Set up stream-specific data */
	php_stream_poll_handle_data *data = emalloc(sizeof(php_stream_poll_handle_data));
	data->res = stream->res;
	intern->handle_data = data;

	/* Add reference to stream */
	GC_ADDREF(data->res);
}

PHP_METHOD(StreamPollHandle, getStream)
{
	ZEND_PARSE_PARAMETERS_NONE();

	php_poll_handle_object *intern = PHP_POLL_HANDLE_OBJ_FROM_ZV(getThis());
	php_stream_poll_handle_data *data = intern->handle_data;

	if (!data || !data->res) {
		RETURN_NULL();
	}

	GC_ADDREF(data->res);
	ZVAL_RES(return_value, data->res);
}

PHP_METHOD(StreamPollHandle, isValid)
{
	ZEND_PARSE_PARAMETERS_NONE();

	php_poll_handle_object *intern = PHP_POLL_HANDLE_OBJ_FROM_ZV(getThis());
	RETURN_BOOL(intern->ops->is_valid(intern));
}

PHP_METHOD(Io_Poll_Watcher, __construct)
{
	zend_throw_error(NULL, "Cannot directly construct Watcher, use Context::add");
}

PHP_METHOD(Io_Poll_Watcher, getHandle)
{
	ZEND_PARSE_PARAMETERS_NONE();

	php_io_poll_watcher_object *intern = PHP_POLL_WATCHER_OBJ_FROM_ZV(getThis());
	if (!intern->handle) {
		RETURN_NULL();
	}

	RETURN_OBJ_COPY(&intern->handle->std);
}

PHP_METHOD(Io_Poll_Watcher, getWatchedEvents)
{
	ZEND_PARSE_PARAMETERS_NONE();

	php_io_poll_watcher_object *intern = PHP_POLL_WATCHER_OBJ_FROM_ZV(getThis());
	php_io_poll_events_to_event_enums(intern->watched_events, return_value);
}

PHP_METHOD(Io_Poll_Watcher, getTriggeredEvents)
{
	ZEND_PARSE_PARAMETERS_NONE();

	php_io_poll_watcher_object *intern = PHP_POLL_WATCHER_OBJ_FROM_ZV(getThis());
	php_io_poll_events_to_event_enums(intern->triggered_events, return_value);
}

PHP_METHOD(Io_Poll_Watcher, getData)
{
	ZEND_PARSE_PARAMETERS_NONE();

	php_io_poll_watcher_object *intern = PHP_POLL_WATCHER_OBJ_FROM_ZV(getThis());
	ZVAL_COPY(return_value, &intern->data);
}

PHP_METHOD(Io_Poll_Watcher, hasTriggered)
{
	zval *event_enum;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJECT_OF_CLASS(event_enum, php_io_poll_event_class_entry)
	ZEND_PARSE_PARAMETERS_END();

	uint32_t event_bit = php_io_poll_event_enum_to_bit(Z_OBJ_P(event_enum));

	php_io_poll_watcher_object *intern = PHP_POLL_WATCHER_OBJ_FROM_ZV(getThis());
	RETURN_BOOL((intern->triggered_events & event_bit) != 0);
}

PHP_METHOD(Io_Poll_Watcher, isActive)
{
	ZEND_PARSE_PARAMETERS_NONE();

	php_io_poll_watcher_object *intern = PHP_POLL_WATCHER_OBJ_FROM_ZV(getThis());
	RETURN_BOOL(intern->active);
}

PHP_METHOD(Io_Poll_Watcher, modify)
{
	zval *event_enums;
	zval *data = NULL;

	ZEND_PARSE_PARAMETERS_START(1, 2)
		Z_PARAM_ARRAY(event_enums)
		Z_PARAM_OPTIONAL
		Z_PARAM_ZVAL(data)
	ZEND_PARSE_PARAMETERS_END();

	uint32_t events = php_io_poll_event_enums_to_events(event_enums);
	if (!events) {
		zend_argument_type_error(1, "must be array of Event enums");
		RETURN_THROWS();
	}

	php_io_poll_watcher_object *intern = PHP_POLL_WATCHER_OBJ_FROM_ZV(getThis());

	/* Modify events first */
	if (php_io_poll_watcher_modify_events(intern, events) != SUCCESS) {
		RETURN_THROWS();
	}

	/* Then modify data if provided */
	if (data) {
		if (php_io_poll_watcher_modify_data(intern, data) != SUCCESS) {
			RETURN_THROWS();
		}
	}
}

PHP_METHOD(Io_Poll_Watcher, modifyEvents)
{
	zval *event_enums;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_ARRAY(event_enums)
	ZEND_PARSE_PARAMETERS_END();

	uint32_t events = php_io_poll_event_enums_to_events(event_enums);
	if (!events) {
		zend_argument_type_error(1, "must be array of Event enums");
		RETURN_THROWS();
	}

	php_io_poll_watcher_object *intern = PHP_POLL_WATCHER_OBJ_FROM_ZV(getThis());

	if (php_io_poll_watcher_modify_events(intern, events) != SUCCESS) {
		RETURN_THROWS();
	}
}

PHP_METHOD(Io_Poll_Watcher, modifyData)
{
	zval *data;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_ZVAL(data)
	ZEND_PARSE_PARAMETERS_END();

	php_io_poll_watcher_object *intern = PHP_POLL_WATCHER_OBJ_FROM_ZV(getThis());

	if (php_io_poll_watcher_modify_data(intern, data) != SUCCESS) {
		RETURN_THROWS();
	}
}

PHP_METHOD(Io_Poll_Watcher, remove)
{
	ZEND_PARSE_PARAMETERS_NONE();

	php_io_poll_watcher_object *intern = PHP_POLL_WATCHER_OBJ_FROM_ZV(getThis());

	if (!intern->active || !intern->context) {
		/* Closing the stream already removed it, so this is just the expected cleanup */
		if (intern->closed) {
			return;
		}
		zend_throw_exception(
				php_io_poll_inactive_watcher_class_entry, "Cannot remove inactive watcher", 0);
		RETURN_THROWS();
	}

	php_io_poll_context_retire_watcher(intern->context, intern);
}

PHP_METHOD(Io_Poll_Context, __construct)
{
	zval *backend_obj = NULL;

	ZEND_PARSE_PARAMETERS_START(0, 1)
		Z_PARAM_OPTIONAL
		Z_PARAM_OBJECT_OF_CLASS(backend_obj, php_io_poll_backend_class_entry)
	ZEND_PARSE_PARAMETERS_END();

	php_io_poll_context_object *intern = PHP_POLL_CONTEXT_OBJ_FROM_ZV(getThis());

	if (intern->ctx) {
		zend_throw_error(NULL, "Io\\Poll\\Context object is already constructed");
		RETURN_THROWS();
	}

	php_poll_backend_type backend_type = PHP_POLL_BACKEND_AUTO;
	if (backend_obj != NULL) {
		backend_type = php_io_poll_backend_enum_to_type(Z_OBJ_P(backend_obj));
	}

	intern->ctx = php_poll_create(backend_type, 0);

	if (!intern->ctx) {
		zend_throw_exception_ex(
				php_io_poll_failed_backend_unavailable_class_entry, 0, "Backend %s not available",
				php_io_poll_backend_type_to_name(backend_type));
		RETURN_THROWS();
	}

	if (php_poll_init(intern->ctx) != SUCCESS) {
		php_poll_error err = php_poll_get_error(intern->ctx);
		php_poll_destroy(intern->ctx);
		intern->ctx = NULL;
		php_io_poll_throw_failed_operation(php_io_poll_failed_context_init_class_entry,
				"Failed to initialize polling context", err);
		RETURN_THROWS();
	}

	intern->watchers = emalloc(sizeof(HashTable));
	zend_hash_init(intern->watchers, 8, NULL, ZVAL_PTR_DTOR, 0);
	intern->genid = php_child_generate();
}

PHP_METHOD(Io_Poll_Context, add)
{
	zval *handle_obj, *event_enums;
	uint32_t events;
	zval *data = NULL;

	ZEND_PARSE_PARAMETERS_START(2, 3)
		Z_PARAM_OBJECT_OF_CLASS(handle_obj, php_io_poll_handle_class_entry)
		Z_PARAM_ARRAY(event_enums)
		Z_PARAM_OPTIONAL
		Z_PARAM_ZVAL(data)
	ZEND_PARSE_PARAMETERS_END();

	php_io_poll_context_object *intern = PHP_POLL_CONTEXT_OBJ_FROM_ZV(getThis());
	php_poll_handle_object *handle = PHP_POLL_HANDLE_OBJ_FROM_ZV(handle_obj);

	events = php_io_poll_event_enums_to_events(event_enums);
	if (!events) {
		zend_argument_type_error(2, "must be array of Event enums");
		RETURN_THROWS();
	}

	/* Getting the fd can run userspace code so repeat until the handle fd has no watcher */
	php_socket_t fd;
	while (true) {
		fd = php_poll_handle_get_fd(handle);
		if (fd == SOCK_ERR) {
			zend_throw_exception(
					php_io_poll_invalid_handle_class_entry, "Invalid handle for polling", 0);
			RETURN_THROWS();
		}
		if (EG(exception)) {
			RETURN_THROWS();
		}

		zval *existing_zv = zend_hash_index_find(intern->watchers, (zend_ulong) fd);
		if (!existing_zv) {
			break;
		}
		php_io_poll_watcher_object *existing = PHP_POLL_WATCHER_OBJ_FROM_ZOBJ(Z_OBJ_P(existing_zv));

		GC_ADDREF(&existing->std);
		bool already_watched = php_poll_handle_get_fd(existing->handle) == fd && existing->active;
		if (!already_watched && existing->active && !EG(exception)) {
			php_io_poll_context_retire_watcher(intern, existing);
		}
		OBJ_RELEASE(&existing->std);

		if (EG(exception)) {
			RETURN_THROWS();
		}
		if (already_watched) {
			zend_throw_exception(
					php_io_poll_handle_already_watched_class_entry, "Handle already added", 0);
			RETURN_THROWS();
		}
	}

	/* After the loop as userspace code can fork */
	if (!php_io_poll_context_rebuild_after_fork_or_throw(intern)) {
		RETURN_THROWS();
	}

	/* Create watcher object */
	object_init_ex(return_value, php_io_poll_watcher_class_entry);
	php_io_poll_watcher_object *watcher = PHP_POLL_WATCHER_OBJ_FROM_ZV(return_value);

	watcher->handle = handle;
	watcher->watched_events = events;
	watcher->triggered_events = 0;

	GC_ADDREF(&handle->std);

	if (data) {
		ZVAL_COPY(&watcher->data, data);
	} else {
		ZVAL_NULL(&watcher->data);
	}

	/* Add to poll context */
	if (php_poll_add(intern->ctx, (int) fd, events, watcher) != SUCCESS) {
		php_poll_error err = php_poll_get_error(intern->ctx);
		if (err == PHP_POLL_ERR_EXISTS) {
			zend_throw_exception(
					php_io_poll_handle_already_watched_class_entry, "Handle already added", 0);
		} else {
			php_io_poll_throw_failed_operation(
					php_io_poll_failed_handle_add_class_entry, "Failed to add handle", err);
		}
		RETURN_THROWS();
	}

	/* Store in our watchers map */
	zval watcher_zv;
	ZVAL_OBJ(&watcher_zv, &watcher->std);
	GC_ADDREF(&watcher->std);
	zend_hash_index_add_new(intern->watchers, (zend_ulong) fd, &watcher_zv);

	watcher->active = true;
	watcher->context = intern;
	watcher->fd = fd;
	watcher->ext_ops = php_poll_handle_get_ext_ops(handle->ops);
	if (php_io_poll_watcher_reads_buffered(watcher)) {
		intern->buffered_readers = true;
	}

	if (handle->ops == &php_stream_poll_handle_ops) {
		php_stream *stream = php_stream_poll_handle_get_stream(handle);
		if (stream) {
			php_io_poll_stream_watch(stream, watcher);
		}
	}
}

PHP_METHOD(Io_Poll_Context, wait)
{
	php_date_time_duration *timeout = NULL;
	zend_long max_events = 0;
	bool max_events_is_null = true;

	ZEND_PARSE_PARAMETERS_START(0, 2)
		Z_PARAM_OPTIONAL
		Z_PARAM_DATE_TIME_DURATION_OR_NULL(timeout)
		Z_PARAM_LONG_OR_NULL(max_events, max_events_is_null)
	ZEND_PARSE_PARAMETERS_END();

	php_io_poll_context_object *intern = PHP_POLL_CONTEXT_OBJ_FROM_ZV(getThis());

	/* Build timespec from php_date_time_duration, or NULL for indefinite */
	struct timespec timeout_ts;
	if (timeout) {
		if (timeout->duration.negative) {
			zend_argument_value_error(1, "must not be negative");
			RETURN_THROWS();
		}

		timeout_ts.tv_sec = timeout->duration.seconds;
		timeout_ts.tv_nsec = timeout->duration.nanoseconds;
	}

	if (!php_io_poll_context_rebuild_after_fork_or_throw(intern)) {
		RETURN_THROWS();
	}

	if (max_events_is_null) {
		max_events = php_poll_get_suitable_max_events(intern->ctx);
		if (max_events <= 0) {
			max_events = 64;
		}
	} else if (UNEXPECTED(max_events <= 0)) {
		zend_argument_value_error(2, "must be greater than 0");
		RETURN_THROWS();
	} else if (ZEND_LONG_INT_OVFL(max_events)) {
		zend_argument_value_error(2, "must be less than or equal to %d", INT_MAX);
		RETURN_THROWS();
	}

	/* Buffered watchers go first, then a non-blocking backend check */
	php_io_poll_watcher_object **buffered = NULL;
	int n_buffered = 0;
	if (intern->buffered_readers) {
		ZEND_HASH_FOREACH_VAL(intern->watchers, zval *zv) {
			php_io_poll_watcher_object *watcher = PHP_POLL_WATCHER_OBJ_FROM_ZOBJ(Z_OBJ_P(zv));
			if (watcher->disarmed || !php_io_poll_watcher_reads_buffered(watcher)
					|| !watcher->ext_ops->has_buffered_data(watcher->handle)) {
				continue;
			}
			if (!buffered) {
				buffered = safe_emalloc((size_t) max_events, sizeof(*buffered), 0);
			}
			buffered[n_buffered++] = watcher;
			if (n_buffered == max_events) {
				break;
			}
		} ZEND_HASH_FOREACH_END();
	}

	php_poll_event *events = safe_emalloc((size_t) max_events, sizeof(*events), 0);
	int num_events = 0;
	if (n_buffered < max_events) {
		struct timespec zero_ts = {0, 0};
		num_events = php_poll_wait(intern->ctx, events, (int) max_events - n_buffered,
				n_buffered ? &zero_ts : (timeout ? &timeout_ts : NULL));
		if (num_events < 0) {
			php_poll_error err = php_poll_get_error(intern->ctx);
			if (n_buffered == 0 || err != PHP_POLL_ERR_INTERRUPTED) {
				efree(events);
				if (buffered) {
					efree(buffered);
				}
				php_io_poll_throw_failed_operation(
						php_io_poll_failed_wait_class_entry, "Poll wait failed", err);
				RETURN_THROWS();
			}
			/* The buffered data is the result */
			num_events = 0;
		}
	}

	array_init_size(return_value, (uint32_t) (n_buffered + num_events));

	for (int i = 0; i < n_buffered; i++) {
		php_io_poll_watcher_object *watcher = buffered[i];
		watcher->triggered_events = PHP_POLL_READ;
		watcher->reported = true;

		zval watcher_zv;
		ZVAL_OBJ_COPY(&watcher_zv, &watcher->std);
		add_next_index_zval(return_value, &watcher_zv);
	}

	for (int i = 0; i < num_events; i++) {
		php_io_poll_watcher_object *watcher = (php_io_poll_watcher_object *) events[i].data;
		if (!watcher) {
			continue;
		}
		if (watcher->watched_events & PHP_POLL_ONESHOT) {
			watcher->disarmed = true;
		}
		if (watcher->reported) {
			/* Already reported from its buffer */
			watcher->triggered_events |= events[i].revents;
			continue;
		}
		watcher->triggered_events = events[i].revents;

		zval watcher_zv;
		ZVAL_OBJ_COPY(&watcher_zv, &watcher->std);
		add_next_index_zval(return_value, &watcher_zv);
	}

	/* Reset the per-wait flag. A buffer-only one-shot is still armed in the backend */
	for (int i = 0; i < n_buffered; i++) {
		php_io_poll_watcher_object *watcher = buffered[i];
		watcher->reported = false;
		if ((watcher->watched_events & PHP_POLL_ONESHOT) && !watcher->disarmed) {
			watcher->disarmed = true;
			php_poll_remove(intern->ctx, (int) watcher->fd);
		}
	}

	efree(events);
	if (buffered) {
		efree(buffered);
	}
}

PHP_METHOD(Io_Poll_Context, getBackend)
{
	ZEND_PARSE_PARAMETERS_NONE();

	php_io_poll_context_object *intern = PHP_POLL_CONTEXT_OBJ_FROM_ZV(getThis());
	php_poll_backend_type backend_type = php_poll_get_backend_type(intern->ctx);
	const char *backend_name = php_io_poll_backend_type_to_name(backend_type);

	RETURN_OBJ_COPY(zend_enum_get_case_cstr(php_io_poll_backend_class_entry, backend_name));
}

/* Initialize the stream poll classes - add to PHP_MINIT_FUNCTION */
PHP_MINIT_FUNCTION(poll)
{
	/* Register backend enum */
	php_io_poll_backend_class_entry = register_class_Io_Poll_Backend();

	/* Register event enum */
	php_io_poll_event_class_entry = register_class_Io_Poll_Event();

	/* Register Handle interface */
	php_io_poll_handle_class_entry = register_class_Io_Poll_Handle();
	php_io_poll_handle_class_entry->interface_gets_implemented = php_stream_poll_handle_implement_interface;

	/* Register StreamPollHandle class */
	php_stream_poll_handle_class_entry
			= register_class_StreamPollHandle(php_io_poll_handle_class_entry);
	php_stream_poll_handle_class_entry->create_object = php_stream_poll_handle_create_object;

	memcpy(&php_io_poll_handle_object_handlers, &std_object_handlers, sizeof(zend_object_handlers));
	php_io_poll_handle_object_handlers.offset = offsetof(php_poll_handle_object, std);
	php_io_poll_handle_object_handlers.free_obj = php_poll_handle_object_free;
	php_io_poll_handle_object_handlers.clone_obj = NULL;
	php_stream_poll_handle_class_entry->default_object_handlers = &php_io_poll_handle_object_handlers;

	/* Register Watcher class */
	php_io_poll_watcher_class_entry = register_class_Io_Poll_Watcher();
	php_io_poll_watcher_class_entry->create_object = php_io_poll_watcher_create_object;

	memcpy(&php_io_poll_watcher_object_handlers, &std_object_handlers,
			sizeof(zend_object_handlers));
	php_io_poll_watcher_object_handlers.offset = offsetof(php_io_poll_watcher_object, std);
	php_io_poll_watcher_object_handlers.free_obj = php_io_poll_watcher_free_object;
	php_io_poll_watcher_object_handlers.get_gc = php_io_poll_watcher_get_gc;
	php_io_poll_watcher_object_handlers.clone_obj = NULL;
	php_io_poll_watcher_class_entry->default_object_handlers = &php_io_poll_watcher_object_handlers;

	/* Register Context class */
	php_io_poll_context_class_entry = register_class_Io_Poll_Context();
	php_io_poll_context_class_entry->create_object = php_io_poll_context_create_object;

	memcpy(&php_io_poll_context_object_handlers, &std_object_handlers,
			sizeof(zend_object_handlers));
	php_io_poll_context_object_handlers.offset = offsetof(php_io_poll_context_object, std);
	php_io_poll_context_object_handlers.free_obj = php_io_poll_context_free_object;
	php_io_poll_context_object_handlers.get_gc = php_io_poll_context_get_gc;
	php_io_poll_context_object_handlers.clone_obj = NULL;
	php_io_poll_context_class_entry->default_object_handlers = &php_io_poll_context_object_handlers;

	/* Register exception hierarchy */
	php_io_exception_class_entry = register_class_Io_IoException(zend_ce_exception);

	php_io_poll_exception_class_entry
			= register_class_Io_Poll_PollException(php_io_exception_class_entry);

	php_io_poll_failed_operation_class_entry = register_class_Io_Poll_FailedPollOperationException(
			php_io_poll_exception_class_entry);

	php_io_poll_failed_context_init_class_entry
			= register_class_Io_Poll_FailedContextInitializationException(
					php_io_poll_failed_operation_class_entry);

	php_io_poll_failed_handle_add_class_entry = register_class_Io_Poll_FailedHandleAddException(
			php_io_poll_failed_operation_class_entry);

	php_io_poll_failed_watcher_mod_class_entry
			= register_class_Io_Poll_FailedWatcherModificationException(
					php_io_poll_failed_operation_class_entry);

	php_io_poll_failed_wait_class_entry = register_class_Io_Poll_FailedPollWaitException(
			php_io_poll_failed_operation_class_entry);

	php_io_poll_failed_backend_unavailable_class_entry = register_class_Io_Poll_BackendUnavailableException(
		php_io_poll_exception_class_entry);

	php_io_poll_inactive_watcher_class_entry = register_class_Io_Poll_InactiveWatcherException(
			php_io_poll_exception_class_entry);

	php_io_poll_handle_already_watched_class_entry
			= register_class_Io_Poll_HandleAlreadyWatchedException(
					php_io_poll_exception_class_entry);

	php_io_poll_invalid_handle_class_entry
			= register_class_Io_Poll_InvalidHandleException(php_io_poll_exception_class_entry);

	/* Initialize polling backends */
	php_poll_register_backends();
	php_poll_handle_register_ext_ops(&php_stream_poll_handle_ops, &php_stream_poll_handle_ext_ops);

	return SUCCESS;
}
