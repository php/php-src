--TEST--
Graceful exit of a destroyed fiber is replaced by exit() in a destructor called during unwinding
--FILE--
<?php

class D {
    public function __destruct() {
        echo "Destructor\n";
        exit("Exit\n");
    }
}

register_shutdown_function(function () {
    echo "Shutdown\n";
});

$fiber = new Fiber(function () {
    $d = new D();
    try {
        Fiber::suspend();
    } finally {
        echo "Finally\n";
    }
    echo "Not reached (fiber)\n";
});
$fiber->start();

unset($fiber); // Destroy fiber object, unwinding it with a graceful exit.

echo "Not reached (main)\n";

?>
--EXPECT--
Finally
Destructor
Exit
Shutdown
