--TEST--
class_alias(): Reserved name error unwinds the stack without executing user code
--FILE--
<?php

class A {
    public function __destruct() {
        echo "Not reached (destructor)\n";
    }
}

function test() {
    $a = new A;
    try {
        class_alias('A', 'self');
        echo "Not reached (after error)\n";
    } catch (Throwable) {
        echo "Not reached (catch)\n";
    } finally {
        echo "Not reached (finally)\n";
    }
}

register_shutdown_function(function () {
    echo "Shutdown\n";
    var_dump(class_exists('self', false));
    eval('class B {} echo B::class, "\n";');
});

array_map(function () {
    test();
    echo "Not reached (callback)\n";
}, [1, 2]);

echo "Not reached (main)\n";

?>
--EXPECTF--
Fatal error: Cannot use "self" as a class alias as it is reserved in %s on line %d
Shutdown
bool(false)
B
