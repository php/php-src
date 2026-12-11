--TEST--
JIT: FETCH_OBJ_W must respect property types on array auto-initialization (function JIT)
--INI--
opcache.enable_cli=1
opcache.jit=function
--EXTENSIONS--
opcache
--FILE--
<?php

class Test {
    public ?int $null = null;
    public int|false $false = false;
    public ?ArrayAccess $object = null;
    public ?array $array = null;

    public function assign() {
        $this->null["k"] = 1;
    }

    public function append() {
        $this->null[] = 1;
    }

    public function nested() {
        $this->null["k"]["l"] = 1;
    }

    public function reference() {
        $ref = &$this->null["k"];
    }

    public function assignFalse() {
        $this->false["k"] = 1;
    }

    public function assignObject() {
        $this->object["k"] = 1;
    }

    public function assignArray() {
        $this->array["k"] = 1;
    }
}

foreach (['assign', 'append', 'nested', 'reference', 'assignFalse', 'assignObject', 'assignArray'] as $method) {
    $test = new Test;
    try {
        $test->$method();
        echo "$method: no exception\n";
    } catch (TypeError $e) {
        echo "$method: ", $e::class, ": ", $e->getMessage(), "\n";
    }
    echo json_encode($test), "\n";
}

$test = new Test;
$test->object = new ArrayObject;
$test->assignObject();
var_dump($test->object["k"]);

?>
--EXPECT--
assign: TypeError: Cannot auto-initialize an array inside property Test::$null of type ?int
{"null":null,"false":false,"object":null,"array":null}
append: TypeError: Cannot auto-initialize an array inside property Test::$null of type ?int
{"null":null,"false":false,"object":null,"array":null}
nested: TypeError: Cannot auto-initialize an array inside property Test::$null of type ?int
{"null":null,"false":false,"object":null,"array":null}
reference: TypeError: Cannot auto-initialize an array inside property Test::$null of type ?int
{"null":null,"false":false,"object":null,"array":null}
assignFalse: TypeError: Cannot auto-initialize an array inside property Test::$false of type int|false
{"null":null,"false":false,"object":null,"array":null}
assignObject: TypeError: Cannot auto-initialize an array inside property Test::$object of type ?ArrayAccess
{"null":null,"false":false,"object":null,"array":null}
assignArray: no exception
{"null":null,"false":false,"object":null,"array":{"k":1}}
int(1)
