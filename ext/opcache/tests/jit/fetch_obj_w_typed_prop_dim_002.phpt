--TEST--
JIT: FETCH_OBJ_W must respect property types on array auto-initialization (tracing JIT)
--INI--
opcache.enable_cli=1
opcache.jit=tracing
--EXTENSIONS--
opcache
--FILE--
<?php

class Test {
    public ?ArrayAccess $object = null;

    public function assign() {
        for ($i = 0; $i < 10; $i++) {
            $this->object["k"] = $i;
        }
    }
}

$test = new Test;
$test->object = new ArrayObject;
$test->assign();
var_dump($test->object["k"]);

for ($i = 0; $i < 3; $i++) {
    $test->object = null;
    try {
        $test->assign();
        echo "no exception\n";
    } catch (TypeError $e) {
        echo $e::class, ": ", $e->getMessage(), "\n";
    }
    var_dump($test->object);
}

?>
--EXPECT--
int(9)
TypeError: Cannot auto-initialize an array inside property Test::$object of type ?ArrayAccess
NULL
TypeError: Cannot auto-initialize an array inside property Test::$object of type ?ArrayAccess
NULL
TypeError: Cannot auto-initialize an array inside property Test::$object of type ?ArrayAccess
NULL
