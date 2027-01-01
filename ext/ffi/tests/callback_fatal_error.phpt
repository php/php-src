--TEST--
FFI: Fatal error in callback is reported once and is not turned into "Throwing from FFI callbacks is not allowed"
--EXTENSIONS--
ffi
zend_test
--FILE--
<?php

class A {
    public function __destruct() {
        echo "Not reached (destructor)\n";
    }
}

$header = <<<HEADER
extern int *(*bug79177_cb)(void);
void bug79177(void);
HEADER;

$ffi = FFI::cdef($header);
$ffi->bug79177_cb = function () {
    $a = new A;
    try {
        class_alias('A', 'self');
        echo "Not reached (after error)\n";
    } catch (Throwable) {
        echo "Not reached (catch)\n";
    } finally {
        echo "Not reached (finally)\n";
    }
};

register_shutdown_function(function () {
    echo "Shutdown\n";
});

try {
    $ffi->bug79177();
    echo "Not reached (after call)\n";
} catch (Throwable) {
    echo "Not reached (outer catch)\n";
} finally {
    echo "Not reached (outer finally)\n";
}

echo "Not reached (main)\n";

?>
--EXPECTF--
Fatal error: Cannot use "self" as a class alias as it is reserved in %s on line %d
Shutdown
