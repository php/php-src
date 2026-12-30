--TEST--
exit() is not discarded by an exception thrown by a destructor during unwinding
--FILE--
<?php

class ThrowingDtor {
    public function __destruct() {
        echo "Destructor\n";
        throw new Exception('from destructor');
    }
}

function test() {
    $obj = new ThrowingDtor();
    exit("Exit\n");
}

register_shutdown_function(function () {
    echo "Shutdown\n";
});

try {
    test();
} catch (Exception $e) {
    echo "Not reached (catch): ", $e->getMessage(), "\n";
}

echo "Not reached (main)\n";

?>
--EXPECT--
Exit
Destructor
Shutdown
