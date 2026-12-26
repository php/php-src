--TEST--
GH-26254: VM interrupt pending as an exception unwinds from the try block into finally
--DESCRIPTION--
An exception thrown in the try block jumps into the finally block. An interrupt
that throws there must not skip the finally block.
--EXTENSIONS--
zend_test
--INI--
zend_test.observer.enabled=1
zend_test.observer.show_output=0
zend_test.observer.observe_function_names=work
zend_test.observer.set_vm_interrupt_on_end=1
--FILE--
<?php
function work() {
    return str_repeat('a', 3);
}

function test() {
    $e = new Exception('from try');
    try {
        work();
        throw $e;
    } finally {
        echo "finally\n";
    }
}

try {
    test();
} catch (Exception $e) {
    echo get_class($e), ': ', $e->getMessage(), "\n";
}
?>
--EXPECT--
finally
Exception: VM interrupt
