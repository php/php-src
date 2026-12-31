--TEST--
GH-26619 (Tracing JIT skips a default parameter value after a VM interrupt on an observed call with argument unpacking)
--EXTENSIONS--
opcache
zend_test
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=tracing
opcache.jit_buffer_size=64M
opcache.jit_hot_func=1
opcache.jit_hot_loop=1
opcache.jit_hot_return=1
opcache.jit_hot_side_exit=1
zend_test.observer.enabled=1
zend_test.observer.observe_all=1
zend_test.observer.show_output=0
zend_test.observer.set_vm_interrupt_on_begin=1
--FILE--
<?php
function f($a, $b = 'default') {
    return $b;
}

foreach ([[1, 2], [1, 2], [1, 2], [1]] as $args) {
    var_dump(f(...$args));
}
?>
--EXPECT--
int(2)
int(2)
int(2)
string(7) "default"
