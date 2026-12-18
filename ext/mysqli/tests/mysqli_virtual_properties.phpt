--TEST--
mysqli properties are virtual
--EXTENSIONS--
mysqli
--FILE--
<?php

foreach (['mysqli_driver', 'mysqli', 'mysqli_result', 'mysqli_stmt', 'mysqli_warning'] as $class) {
    $properties = (new ReflectionClass($class))->getProperties();
    $virtual = array_filter($properties, fn($p) => $p->isVirtual());
    printf("%s: %d of %d virtual\n", $class, count($virtual), count($properties));
}

function test(callable $f) {
    try {
        $f();
    } catch (Error $e) {
        echo get_class($e), ': ', $e->getMessage(), "\n";
    }
}

echo "\nmysqli_driver:\n";
$driver = new mysqli_driver();
var_dump(get_object_vars($driver));
var_dump(json_encode($driver));
$driver->report_mode = MYSQLI_REPORT_OFF;
$driver->report_mode |= MYSQLI_REPORT_ERROR;
var_dump($driver->report_mode);
test(function () use ($driver) { $ref = &$driver->report_mode; });
test(function () use ($driver) { $driver->report_mode[] = 1; });
test(function () use ($driver) { unset($driver->report_mode); });
var_dump($driver->report_mode);

echo "\nmysqli:\n";
$mysqli = mysqli_init();
test(function () use ($mysqli) { $mysqli->errno++; });
test(function () use ($mysqli) { $mysqli->error .= 'x'; });
test(function () use ($mysqli) { $ref = &$mysqli->errno; });
test(function () use ($mysqli) { $mysqli->error_list[] = 1; });
test(function () use ($mysqli) { unset($mysqli->error_list[0]); });
test(function () use ($mysqli) { foreach ($mysqli->error_list as &$error) {} });
test(function () use ($mysqli) { unset($mysqli->errno); });
var_dump(get_object_vars($mysqli));

echo "\nProperties of a child class:\n";
class child_mysqli extends mysqli {
    public int $counter = 1;
    public array $list = [];
    public function __construct() {}
}
$child = new child_mysqli();
$child->counter++;
$child->list[] = 'a';
$ref = &$child->counter;
$ref++;
var_dump($child->counter, $child->list);
unset($child->counter);
var_dump(isset($child->counter));
test(function () use ($child) { unset($child->errno); });

?>
--EXPECT--
mysqli_driver: 4 of 4 virtual
mysqli: 18 of 18 virtual
mysqli_result: 5 of 5 virtual
mysqli_stmt: 10 of 10 virtual
mysqli_warning: 3 of 3 virtual

mysqli_driver:
array(0) {
}
string(2) "{}"
int(1)
Error: Indirect modification of mysqli_driver::$report_mode is not allowed
Error: Indirect modification of mysqli_driver::$report_mode is not allowed
Error: Cannot unset mysqli_driver::$report_mode
int(1)

mysqli:
Error: Cannot write read-only property mysqli::$errno
Error: Cannot write read-only property mysqli::$error
Error: Cannot write read-only property mysqli::$errno
Error: Cannot write read-only property mysqli::$error_list
Error: Cannot write read-only property mysqli::$error_list
Error: Cannot write read-only property mysqli::$error_list
Error: Cannot unset mysqli::$errno
array(0) {
}

Properties of a child class:
int(3)
array(1) {
  [0]=>
  string(1) "a"
}
bool(false)
Error: Cannot unset child_mysqli::$errno
