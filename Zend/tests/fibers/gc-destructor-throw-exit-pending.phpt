--TEST--
exit() is not discarded by an exception thrown by a GC destructor running in the destructor fiber
--FILE--
<?php

class Cycle {
    public $self;

    public function __construct() {
        $this->self = $this;
    }

    public function __destruct() {
        echo "Destructor\n";
        throw new Exception('from destructor');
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

    exit("Exit\n");
}

register_shutdown_function(function () {
    echo "Shutdown\n";
});

$fiber = new Fiber(function () {
    try {
        test();
    } catch (Exception $e) {
        echo "Not reached (catch): ", $e->getMessage(), "\n";
    }
    echo "Not reached (fiber)\n";
});
$fiber->start();

echo "Not reached (main)\n";

?>
--EXPECT--
Exit
Destructor
Shutdown
