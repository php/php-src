--TEST--
Rebinding a nested partial retains the deprecated parameter of the bound closure
--FILE--
<?php
class Writer {
    const HINT = 'omit the argument';
    public function __construct(public string $name) {}
    public function writer(): Closure {
        return function (#[Deprecated(message: self::HINT)] $legacy = null, $end = '.') {
            echo $this->name, $end, "\n";
        };
    }
}
set_error_handler(static function ($level, $message) {
    echo substr($message, strpos($message, 'Passing argument')), "\n";
});
$writer = (new Writer('original'))->writer();
$partial = $writer(end: '!', ...);
$nested = $partial(legacy: ?);
$rebound = $nested->bindTo(new Writer('rebound'));
$clone = clone $rebound;
unset($writer, $partial, $nested, $rebound);
gc_collect_cycles();
$clone(null);
?>
--EXPECT--
Passing argument #1 ($legacy) is deprecated, omit the argument
rebound!
