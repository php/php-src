--TEST--
zend_error_unwind() in a GC destructor running in the destructor fiber replaces the graceful exit of a destroyed fiber
--EXTENSIONS--
zend_test
--FILE--
<?php

class Cycle {
    public $self;

    public function __construct() {
        $this->self = $this;
    }

    public function __destruct() {
        echo "Destructor\n";
        /* Fatal error that unwinds the stack */
        zend_test_error_unwind(E_ERROR, 'test error');
        echo "Not reached (destructor)\n";
    }
}

function test() {
    global $keep;

    /* Garbage cycle, collected by the next GC run */
    new Cycle();

    /* Releasing $objects during unwinding adds every element to the root
     * buffer, as they are still referenced by $keep. This triggers a GC run
     * while the graceful exit is pending. */
    $objects = [];
    for ($i = 0; $i < 20000; $i++) {
        $objects[] = $keep[] = new stdClass();
    }

    Fiber::suspend();
}

register_shutdown_function(function () {
    echo "Shutdown\n";
});

$fiber = new Fiber(function () {
    test();
    echo "Not reached (fiber)\n";
});
$fiber->start();

unset($fiber); // Destroy fiber object, unwinding it with a graceful exit.

echo "Not reached (main)\n";

?>
--EXPECTF--
Destructor

Fatal error: test error in %s on line %d
Shutdown
