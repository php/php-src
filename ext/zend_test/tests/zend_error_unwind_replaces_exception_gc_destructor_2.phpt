--TEST--
zend_error_unwind() in a GC destructor replaces the exception of a previous GC destructor
--EXTENSIONS--
zend_test
--FILE--
<?php

class Cycle {
    public static $count = 0;
    public $self;

    public function __construct() {
        $this->self = $this;
    }

    public function __destruct() {
        $n = ++self::$count;
        echo "Destructor $n\n";
        if ($n === 2) {
            /* Fatal error that unwinds the stack. The remaining destructor is
             * not called. */
            zend_test_error_unwind(E_ERROR, 'test error');
            echo "Not reached (destructor)\n";
        }
        throw new Exception("from destructor $n");
    }
}

register_shutdown_function(function () {
    echo "Shutdown\n";
});

$fiber = new Fiber(function () {
    /* Garbage cycles, collected by the next GC run */
    new Cycle();
    new Cycle();
    new Cycle();

    try {
        /* Destructors run in the destructor fiber */
        gc_collect_cycles();
    } catch (Exception $e) {
        echo "Not reached (catch): ", $e->getMessage(), "\n";
    }
    echo "Not reached (fiber)\n";
});
$fiber->start();

echo "Not reached (main)\n";

?>
--EXPECTF--
Destructor 1
Destructor 2

Fatal error: test error in %s on line %d
Shutdown
