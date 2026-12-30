--TEST--
Exception discarded by a pending exit() during GC may itself release an object with a throwing destructor - infinite
--SKIPIF--
<?php
if (getenv("USE_ZEND_ALLOC") === "0") die("skip requires zmm");
?>
--FILE--
<?php

class ThrowingDtor {
    public function __destruct() {
        throw new ThrowingDtor('from nested destructor');
    }
}

class HolderException extends Exception {
    public $object;
}

class Cycle {
    public $self;

    public function __construct() {
        $this->self = $this;
    }

    public function __destruct() {
        echo __METHOD__, PHP_EOL;
        $e = new HolderException('from destructor');
        $e->object = new ThrowingDtor();
        throw $e;
    }
}

function test() {
    global $keep;

    /* Garbage cycle, collected by the next GC run */
    new Cycle();

    /* Releasing $objects during unwinding adds every element to the root
     * buffer, as they are still referenced by $keep. This triggers a GC run
     * while exit() is pending. */
    $objects = [];
    for ($i = 0; $i < 20000; $i++) {
        $objects[] = $keep[] = new stdClass();
    }

    exit('Exit' . PHP_EOL);
}

register_shutdown_function(function () {
    echo 'Shutdown', PHP_EOL;
});

$fiber = new Fiber(function () {
    try {
        test();
    } catch (Exception $e) {
        echo $e::class, ': ', $e->getMessage(), PHP_EOL;
    }
    echo 'Not reached (fiber)', PHP_EOL;
});
$fiber->start();

echo 'Not reached (main)', PHP_EOL;

?>
--EXPECTF--
Exit
Cycle::__destruct

Fatal error: Allowed memory size of 134217728 bytes exhausted %S(tried to allocate %d bytes) in %s on line %d
Shutdown
