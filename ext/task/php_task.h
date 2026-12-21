/* task extension for PHP */

#ifndef PHP_TASK_H
# define PHP_TASK_H

extern zend_module_entry task_module_entry;
# define phpext_task_ptr &task_module_entry

# define PHP_TASK_VERSION "0.1.0"

# if defined(ZTS) && defined(COMPILE_DL_TASK)
ZEND_TSRMLS_CACHE_EXTERN()
# endif

#endif	/* PHP_TASK_H */
