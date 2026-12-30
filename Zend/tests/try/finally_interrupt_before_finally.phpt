--TEST--
GH-26254: VM interrupt throwing as the try block falls through or returns into finally
--DESCRIPTION--
FAST_CALL jumps from the end of the try block into the finally block. An
interrupt that throws there belongs to the try block, so the finally block must
still run.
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

function fall_through() {
    try {
        work();
    } finally {
        echo "finally (fall through)\n";
    }
}

function return_from_try() {
    try {
        return work();
    } finally {
        echo "finally (return)\n";
    }
}

foreach (['fall_through', 'return_from_try'] as $test) {
    try {
        var_dump($test());
    } catch (Exception $e) {
        echo get_class($e), ': ', $e->getMessage(), "\n";
    }
}
?>
--EXPECT--
finally (fall through)
Exception: VM interrupt
finally (return)
Exception: VM interrupt
