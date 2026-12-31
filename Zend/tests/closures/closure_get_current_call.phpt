--TEST--
Closure::getCurrent() inside Closure::call()
--FILE--
<?php

class Counter {
    private $n = 0;
}

$recursive = function () {
    $self = Closure::getCurrent();
    if (++$this->n < 3) {
        return $self();
    }
    return $this->n;
};
var_dump($recursive->call(new Counter));

$capture = function () {
    $this->n++;
    var_dump(Closure::getCurrent() === Closure::getCurrent());
    return Closure::getCurrent();
};
$captured = $capture->call(new Counter);
var_dump($captured() === $captured);
var_dump($captured);

?>
--EXPECTF--
int(3)
bool(true)
bool(true)
bool(true)
object(Closure)#%d (4) {
  ["name"]=>
  string(%d) "{closure:%s:%d}"
  ["file"]=>
  string(%d) "%s"
  ["line"]=>
  int(16)
  ["this"]=>
  object(Counter)#%d (1) {
    ["n":"Counter":private]=>
    int(2)
  }
}
