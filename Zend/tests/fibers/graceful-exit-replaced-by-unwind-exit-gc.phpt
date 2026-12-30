--TEST--
Graceful exit of a destroyed fiber is replaced by exit() in a GC destructor running in the destructor fiber
--FILE--
<?php

class Cycle {
    public $self;

    public function __construct() {
        $this->self = $this;
    }

    public function __destruct() {
        echo "Destructor\n";
        exit("Exit\n");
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
--EXPECT--
Destructor
Exit
Shutdown
