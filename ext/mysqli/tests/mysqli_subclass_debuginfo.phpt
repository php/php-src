--TEST--
__debugInfo() of a mysqli subclass is used by var_dump() and print_r()
--EXTENSIONS--
mysqli
--FILE--
<?php

class debug_mysqli extends mysqli {
    public function __construct() {}

    public function __debugInfo(): array {
        return ['custom' => 'debug info'];
    }
}

class plain_mysqli extends mysqli {
    public function __construct() {}
}

$debug = new debug_mysqli();
var_dump($debug);
print_r($debug);
echo "\n";

$plain = new plain_mysqli();
echo str_contains(print_r($plain, true), '[client_version] =>') ? "mysqli properties shown\n" : "mysqli properties missing\n";

?>
--EXPECT--
object(debug_mysqli)#1 (1) {
  ["custom"]=>
  string(10) "debug info"
}
debug_mysqli Object
(
    [custom] => debug info
)

mysqli properties shown
