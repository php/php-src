/* This is a generated file, edit task.stub.php instead.
 * Stub hash: 009ad494bb86279000476699a392a7ef92ff2f90 */

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_test1, 0, 0, IS_VOID, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_test2, 0, 0, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, str, IS_STRING, 0, "\"\"")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_class_TaskManager___construct, 0, 0, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, workers, IS_LONG, 0, "2")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_TaskManager_getWorkerCount, 0, 0, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_TaskManager_executeFunction, 0, 1, IS_VOID, 0)
	ZEND_ARG_OBJ_INFO(0, handler, Closure, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_TaskManager_start, 0, 0, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

#define arginfo_class_TaskManager_shutdown arginfo_class_TaskManager_start

#define arginfo_class_TaskManager_addFunction arginfo_class_TaskManager_executeFunction

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_TaskManager_run, 0, 1, _IS_BOOL, 0)
	ZEND_ARG_TYPE_INFO(0, data, IS_MIXED, 0)
ZEND_END_ARG_INFO()

ZEND_FUNCTION(test1);
ZEND_FUNCTION(test2);
ZEND_METHOD(TaskManager, __construct);
ZEND_METHOD(TaskManager, getWorkerCount);
ZEND_METHOD(TaskManager, executeFunction);
ZEND_METHOD(TaskManager, start);
ZEND_METHOD(TaskManager, shutdown);
ZEND_METHOD(TaskManager, addFunction);
ZEND_METHOD(TaskManager, run);

static const zend_function_entry ext_functions[] = {
	ZEND_FE(test1, arginfo_test1)
	ZEND_FE(test2, arginfo_test2)
	ZEND_FE_END
};

static const zend_function_entry class_TaskManager_methods[] = {
	ZEND_ME(TaskManager, __construct, arginfo_class_TaskManager___construct, ZEND_ACC_PUBLIC)
	ZEND_ME(TaskManager, getWorkerCount, arginfo_class_TaskManager_getWorkerCount, ZEND_ACC_PUBLIC)
	ZEND_ME(TaskManager, executeFunction, arginfo_class_TaskManager_executeFunction, ZEND_ACC_PUBLIC)
	ZEND_ME(TaskManager, start, arginfo_class_TaskManager_start, ZEND_ACC_PUBLIC)
	ZEND_ME(TaskManager, shutdown, arginfo_class_TaskManager_shutdown, ZEND_ACC_PUBLIC)
	ZEND_ME(TaskManager, addFunction, arginfo_class_TaskManager_addFunction, ZEND_ACC_PUBLIC)
	ZEND_ME(TaskManager, run, arginfo_class_TaskManager_run, ZEND_ACC_PUBLIC)
	ZEND_FE_END
};

static zend_class_entry *register_class_TaskManager(void)
{
	zend_class_entry ce, *class_entry;

	INIT_CLASS_ENTRY(ce, "TaskManager", class_TaskManager_methods);
	class_entry = zend_register_internal_class_with_flags(&ce, NULL, ZEND_ACC_FINAL);

	zval property_workerCount_default_value;
	ZVAL_LONG(&property_workerCount_default_value, 2);
	zend_string *property_workerCount_name = zend_string_init("workerCount", sizeof("workerCount") - 1, true);
	zend_declare_typed_property(class_entry, property_workerCount_name, &property_workerCount_default_value, ZEND_ACC_PRIVATE, NULL, (zend_type) ZEND_TYPE_INIT_MASK(MAY_BE_LONG));
	zend_string_release_ex(property_workerCount_name, true);

	zval property_handler_default_value;
	ZVAL_NULL(&property_handler_default_value);
	zend_string *property_handler_name = zend_string_init("handler", sizeof("handler") - 1, true);
	zend_string *property_handler_class_Closure = zend_string_init("Closure", sizeof("Closure")-1, 1);
	zend_declare_typed_property(class_entry, property_handler_name, &property_handler_default_value, ZEND_ACC_PRIVATE, NULL, (zend_type) ZEND_TYPE_INIT_CLASS(property_handler_class_Closure, 0, MAY_BE_NULL));
	zend_string_release_ex(property_handler_name, true);

	return class_entry;
}
