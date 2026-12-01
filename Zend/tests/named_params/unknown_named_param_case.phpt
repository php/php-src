--TEST--
Suggest the correct case of an unknown named parameter
--FILE--
<?php
function example($timeout, $other = null) {}
function ambiguous($timeout, $TIMEOUT) {}
function variadic($timeout = 0, ...$options) {
    var_dump($options);
}

foreach ([
    fn() => example(TimeOut: 10),
    fn() => example(tiemout: 10),
    fn() => example(time_out: 10),
    fn() => ambiguous(TimeOut: 10),
    fn() => ambiguous(timeout: 10, TimeOut: 20),
    fn() => example(10, TimeOut: 20),
    fn() => example(timeout: 10, TimeOut: 20),
    fn() => example(other: 1, TimeOut: 10),
    fn() => example(...['TimeOut' => 10]),
    fn() => (new ReflectionFunction('example'))->invokeArgs(['TimeOut' => 10]),
    fn() => strlen(String: 'value'),
] as $call) {
    try {
        $call();
    } catch (Error $e) {
        echo $e->getMessage(), "\n";
    }
}

variadic(TimeOut: 10);
?>
--EXPECT--
Unknown named parameter $TimeOut. The parameter $timeout differs only in case.
Unknown named parameter $tiemout
Unknown named parameter $time_out
Unknown named parameter $TimeOut
Unknown named parameter $TimeOut
Unknown named parameter $TimeOut
Unknown named parameter $TimeOut
Unknown named parameter $TimeOut. The parameter $timeout differs only in case.
Unknown named parameter $TimeOut. The parameter $timeout differs only in case.
Unknown named parameter $TimeOut. The parameter $timeout differs only in case.
Unknown named parameter $String. The parameter $string differs only in case.
array(1) {
  ["TimeOut"]=>
  int(10)
}
