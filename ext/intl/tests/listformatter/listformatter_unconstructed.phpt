--TEST--
IntlListFormatter::format() rejects an unconstructed object
--EXTENSIONS--
intl
--FILE--
<?php
$escaped = null;
$arg = new class($escaped) {
    public function __construct(private &$out) {}
    public function __toString(): string {
        $this->out = debug_backtrace(DEBUG_BACKTRACE_PROVIDE_OBJECT)[1]['object'];
        throw new Exception('abort constructor');
    }
};

try {
    new IntlListFormatter($arg);
} catch (Exception $e) {
}

foreach ([[], ['a', 'b']] as $items) {
    try {
        var_dump($escaped->format($items));
    } catch (Error $e) {
        echo $e::class, ': ', $e->getMessage(), "\n";
    }
}
?>
--EXPECT--
Error: Found unconstructed IntlListFormatter
Error: Found unconstructed IntlListFormatter
