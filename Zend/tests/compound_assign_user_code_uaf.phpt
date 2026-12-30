--TEST--
GH-26089: Use-after-free in compound assignment when user code modifies the container
--FILE--
<?php
#[AllowDynamicProperties]
class Victim {}

class GrowObject {
    public function __toString(): string {
        global $v;
        for ($i = 0; $i < 128; $i++) {
            $v->{"pad_$i"} = $i;
        }
        return "X";
    }
}

$v = new Victim();
$v->p = str_repeat("A", 32);
$v->p .= new GrowObject();
var_dump($v->p, count(get_object_vars($v)));

class GrowArray {
    public function __toString(): string {
        global $container;
        for ($i = 0; $i < 128; $i++) {
            $container["grow_$i"] = $i;
        }
        return "X";
    }
}

$container = [];
for ($i = 0; $i < 8; $i++) {
    $container["k$i"] = str_repeat("A", 32);
}
$container["k0"] .= new GrowArray();
var_dump($container["k0"], count($container));

class ReleaseObject {
    public function __toString(): string {
        global $o;
        $o = null;
        return "X";
    }
}

class Holder {
    public $p = "B";
    public function __destruct() {
        echo "Holder::__destruct\n";
    }
}

$o = new Holder();
var_dump($o->p .= new ReleaseObject());
var_dump($o);

set_error_handler(function () {
    global $a;
    $a = null;
    return true;
});
$a = ["k" => "C"];
var_dump($a["k"] .= []);
var_dump($a);
class WriteOtherKey {
    public function __toString(): string {
        global $w;
        $w["y"] = 1;
        return "!";
    }
}

$w = ["x" => "hello"];
$w["x"] .= new WriteOtherKey();
var_dump($w);

class CopyArray {
    public function __toString(): string {
        global $c, $copy;
        $copy = $c;
        return "!";
    }
}

$c = ["x" => "hello"];
$c["x"] .= new CopyArray();
var_dump($c["x"], $copy["x"]);
?>
--EXPECT--
string(33) "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAX"
int(129)
string(33) "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAX"
int(136)
Holder::__destruct
string(2) "BX"
NULL
string(6) "CArray"
NULL
array(2) {
  ["x"]=>
  string(6) "hello!"
  ["y"]=>
  int(1)
}
string(6) "hello!"
string(5) "hello"
