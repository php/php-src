/* task extension for PHP */

#ifdef HAVE_CONFIG_H
# include <config.h>
#endif

#include "php.h"
#include "ext/standard/info.h"
#include "php_task.h"
#include "task_arginfo.h"
#include "zend_closures.h"
/* Native C libraries */
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
#include "zend_exceptions.h"

#ifndef ZEND_PARSE_PARAMETERS_NONE
#define ZEND_PARSE_PARAMETERS_NONE() \
    ZEND_PARSE_PARAMETERS_START(0, 0) \
    ZEND_PARSE_PARAMETERS_END()
#endif

#define MAX_WORKERS 256

static zend_class_entry *task_manager_ce;
static zend_object_handlers task_manager_handlers;


/* =========================================
 * Native structures
 * ========================================= */

typedef struct {
    pid_t *workers;
    int created_count;
    int task_pipe;
} TaskPool;


typedef struct {

    TaskPool *pool;

    zend_object std;

} TaskManagerObject;


/* =========================================
 * Native object helpers
 * ========================================= */

static TaskManagerObject *task_get_object(zend_object *obj)
{
    return (TaskManagerObject *)(
        (char *)obj - offsetof(TaskManagerObject, std)
    );
}


static zend_long task_get_worker_count(zend_object *obj)
{
    zval rv;

    zval *value = zend_read_property(
        task_manager_ce,
        obj,
        ZEND_STRL("workerCount"),
        false,
        &rv
    );

    if (Z_TYPE_P(value) != IS_LONG) {
        return 0;
    }

    return Z_LVAL_P(value);
}


/* Each child inherits the registered closure at fork time. The pipe is a
 * shared FIFO: a child reads another value only after its callback finishes. */
static void task_worker(int task_pipe, zval *handler)
{
    zend_long value;

    while (true) {
        size_t received = 0;
        while (received < sizeof(value)) {
            ssize_t n = read(task_pipe, (char *)&value + received, sizeof(value) - received);
            if (n == 0) {
                close(task_pipe);
                _exit(0);
            }
            if (n < 0) {
                if (errno == EINTR) {
                    continue;
                }
                close(task_pipe);
                _exit(1);
            }
            received += (size_t)n;
        }

        zval argument, retval;
        ZVAL_LONG(&argument, value);
        ZVAL_UNDEF(&retval);
        zend_result result = call_user_function(NULL, nullptr, handler, &retval, 1, &argument);
        if (Z_TYPE(retval) != IS_UNDEF) {
            zval_ptr_dtor(&retval);
        }
        if (result == FAILURE || EG(exception)) {
            fprintf(stderr, "TaskManager worker callback failed\n");
            if (EG(exception)) {
                zend_clear_exception();
            }
        }
    }
}

static void task_pool_shutdown(TaskPool *pool)
{
    if (pool == NULL) {
        return;
    }

    close(pool->task_pipe);
    for (int i = 0; i < pool->created_count; i++) {
        int status;
        while (waitpid(pool->workers[i], &status, 0) < 0 && errno == EINTR) {
        }
    }
    free(pool->workers);
    free(pool);
}

static TaskPool *task_pool_create(int count, zval *handler)
{
    int pipe_fds[2];
    TaskPool *pool = calloc(1, sizeof(*pool));
    if (pool == NULL) {
        return nullptr;
    }
    pool->workers = calloc((size_t)count, sizeof(pid_t));
    if (pool->workers == NULL || pipe(pipe_fds) != 0) {
        free(pool->workers);
        free(pool);
        return nullptr;
    }

    pool->task_pipe = pipe_fds[1];
    fflush(nullptr);
    for (int i = 0; i < count; i++) {
        pid_t pid = fork();
        if (pid < 0) {
            close(pipe_fds[0]);
            task_pool_shutdown(pool);
            return nullptr;
        }
        if (pid == 0) {
            close(pipe_fds[1]);
            task_worker(pipe_fds[0], handler);
            _exit(1);
        }
        pool->workers[pool->created_count++] = pid;
    }
    close(pipe_fds[0]);
    return pool;
}

static bool task_enqueue(TaskPool *pool, zend_long value)
{
    const char *bytes = (const char *)&value;
    size_t sent = 0;
    while (sent < sizeof(value)) {
        ssize_t n = write(pool->task_pipe, bytes + sent, sizeof(value) - sent);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        sent += (size_t)n;
    }
    return true;
}


/* =========================================
 * Zend object creation
 * ========================================= */

static zend_object *task_create_object(
    zend_class_entry *ce
)
{
    TaskManagerObject *obj = zend_object_alloc(
        sizeof(TaskManagerObject),
        ce
    );

    obj->pool = nullptr;

    zend_object_std_init(
        &obj->std,
        ce
    );

    object_properties_init(
        &obj->std,
        ce
    );

    obj->std.handlers = &task_manager_handlers;

    return &obj->std;
}


/* =========================================
 * Zend object destruction
 * ========================================= */

static void task_free_object(zend_object *object)
{
    TaskManagerObject *obj = task_get_object(object);

    task_pool_shutdown(obj->pool);

    obj->pool = nullptr;

    zend_object_std_dtor(&obj->std);
}


/* =========================================
 * Temporary native test handler
 * ========================================= */

// static void test_handler(void *arg)
// {
//     const zend_long data = *(zend_long *)arg;
//
//     free(arg);
//
//     printf("Processing task: " ZEND_LONG_FMT "\n", data);
//
//     sleep(2);
//
//     printf("Completed task: " ZEND_LONG_FMT "\n", data);
// }

/* =========================================
 * PHP: TaskManager::__construct()
 * ========================================= */

PHP_METHOD(TaskManager, __construct)
{
    zend_long workers = 2;

    ZEND_PARSE_PARAMETERS_START(0, 1)
        Z_PARAM_OPTIONAL
        Z_PARAM_LONG(workers)
    ZEND_PARSE_PARAMETERS_END();

    if (workers < 1 || workers > MAX_WORKERS) {

        zend_argument_value_error(
            1,
            "must be between 1 and %d",
            MAX_WORKERS
        );

        RETURN_THROWS();
    }

    zend_update_property_long(
        task_manager_ce,
        Z_OBJ_P(ZEND_THIS),
        ZEND_STRL("workerCount"),
        workers
    );
}


/* =========================================
 * PHP: TaskManager::getWorkerCount()
 * ========================================= */

PHP_METHOD(TaskManager, getWorkerCount)
{
    ZEND_PARSE_PARAMETERS_NONE();

    zend_long count = task_get_worker_count(
        Z_OBJ_P(ZEND_THIS)
    );

    if (EG(exception)) {
        RETURN_THROWS();
    }

    RETURN_LONG(count);
}


/* =========================================
 * PHP: TaskManager::addFunction()
 * ========================================= */

PHP_METHOD(TaskManager, addFunction)
{
    zval *handler;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_OBJECT_OF_CLASS(
            handler,
            zend_ce_closure
        )
    ZEND_PARSE_PARAMETERS_END();

    zend_update_property(
        task_manager_ce,
        Z_OBJ_P(ZEND_THIS),
        ZEND_STRL("handler"),
        handler
    );

    php_printf("Handler registered successfully\n");
}
/* =========================================
 * PHP: TaskManager::addFunction()
 * ========================================= */

PHP_METHOD(TaskManager, executeFunction)
{
    zval *handler;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_OBJECT_OF_CLASS(
            handler,
            zend_ce_closure
        )
    ZEND_PARSE_PARAMETERS_END();

    zval arg, retval;
    ZVAL_LONG(&arg, 123);
    ZVAL_UNDEF(&retval);

    zend_result result = call_user_function(NULL, nullptr, handler, &retval, 1, &arg);
    if (Z_TYPE(retval) != IS_UNDEF) {
        zval_ptr_dtor(&retval);
    }
    if (result == FAILURE && !EG(exception)) {
        zend_throw_error(nullptr, "Unable to invoke handler");
    }
}

/* =========================================
 * PHP: TaskManager::start()
 * ========================================= */

PHP_METHOD(TaskManager, start)
{
    ZEND_PARSE_PARAMETERS_NONE();

    TaskManagerObject *obj = task_get_object(
        Z_OBJ_P(ZEND_THIS)
    );

    if (obj->pool != NULL) {

        zend_throw_error(
            nullptr,
            "TaskManager already running"
        );

        RETURN_THROWS();
    }

    zend_long count = task_get_worker_count(
        Z_OBJ_P(ZEND_THIS)
    );

    if (EG(exception)) {
        RETURN_THROWS();
    }

    if (count < 1 || count > MAX_WORKERS) {

        zend_throw_error(
            nullptr,
            "Invalid worker count"
        );

        RETURN_THROWS();
    }

    zval rv;

    zval *handler = zend_read_property(
        task_manager_ce,
        Z_OBJ_P(ZEND_THIS),
        ZEND_STRL("handler"),
        false,
        &rv
    );

    if (EG(exception)) {
        RETURN_THROWS();
    }

    if (Z_TYPE_P(handler) != IS_OBJECT ||
        !instanceof_function(
            Z_OBJCE_P(handler),
            zend_ce_closure
        )) {

        zend_throw_error(
            nullptr,
            "No handler registered"
        );

        RETURN_THROWS();
    }

    php_printf(
        "Creating " ZEND_LONG_FMT " workers...\n",
        count
    );

    /* Fork workers with a copy of the current PHP request and handler. */
    obj->pool = task_pool_create((int)count, handler);

    if (obj->pool == NULL) {

        zend_throw_error(
            nullptr,
            "Unable to create worker pool"
        );

        RETURN_THROWS();
    }

    php_printf("Worker pool started successfully\n");

    RETURN_TRUE;
}

PHP_METHOD(TaskManager, run)
{
    zend_long data;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_LONG(data)
    ZEND_PARSE_PARAMETERS_END();

    const TaskManagerObject *obj = task_get_object(
        Z_OBJ_P(ZEND_THIS)
    );

    if (obj->pool == NULL) {
        zend_throw_error(nullptr, "TaskManager is not running");
        RETURN_THROWS();
    }

    RETURN_BOOL(task_enqueue(obj->pool, data));
}

/* =========================================
 * PHP: TaskManager::shutdown()
 * ========================================= */

PHP_METHOD(TaskManager, shutdown)
{
    ZEND_PARSE_PARAMETERS_NONE();

    TaskManagerObject *obj = task_get_object(
        Z_OBJ_P(ZEND_THIS)
    );

    php_printf("Shutting down TaskManager...\n");

    task_pool_shutdown(obj->pool);

    obj->pool = nullptr;

    RETURN_TRUE;
}


/* =========================================
 * PHP module initialization
 * ========================================= */

PHP_MINIT_FUNCTION(task)
{
    task_manager_ce = register_class_TaskManager();

    task_manager_ce->create_object = task_create_object;

    memcpy(
        &task_manager_handlers,
        zend_get_std_object_handlers(),
        sizeof(zend_object_handlers)
    );

    task_manager_handlers.offset =offsetof(TaskManagerObject, std);

    task_manager_handlers.free_obj =
        task_free_object;

    /* Prevent unsafe copying of native state */
    task_manager_handlers.clone_obj = nullptr;

    return SUCCESS;
}


/* =========================================
 * Test PHP functions
 * ========================================= */

PHP_FUNCTION(test1)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_printf(
        "The extension %s is loaded and working!\n",
        "task"
    );
}


PHP_FUNCTION(test2)
{
    char *var = "World";

    size_t var_len = sizeof("World") - 1;

    zend_string *retval;

    ZEND_PARSE_PARAMETERS_START(0, 1)
        Z_PARAM_OPTIONAL
        Z_PARAM_STRING(var, var_len)
    ZEND_PARSE_PARAMETERS_END();

    retval = strpprintf(
        0,
        "Hello %s",
        var
    );

    RETURN_STR(retval);
}


/* =========================================
 * Request initialization
 * ========================================= */

PHP_RINIT_FUNCTION(task)
{
#if defined(ZTS) && defined(COMPILE_DL_TASK)
    ZEND_TSRMLS_CACHE_UPDATE();
#endif

    return SUCCESS;
}


/* =========================================
 * Module information
 * ========================================= */

PHP_MINFO_FUNCTION(task)
{
    php_info_print_table_start();

    php_info_print_table_row(
        2,
        "task support",
        "enabled"
    );

    php_info_print_table_end();
}


/* =========================================
 * Module registration
 * ========================================= */

zend_module_entry task_module_entry = {

    STANDARD_MODULE_HEADER,

    "task",

    ext_functions,

    PHP_MINIT(task),

    nullptr,

    PHP_RINIT(task),

    nullptr,

    PHP_MINFO(task),

    PHP_TASK_VERSION,

    STANDARD_MODULE_PROPERTIES
};


#ifdef COMPILE_DL_TASK

# ifdef ZTS
ZEND_TSRMLS_CACHE_DEFINE()
# endif

ZEND_GET_MODULE(task)

#endif
