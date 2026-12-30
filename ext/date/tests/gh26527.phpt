--TEST--
GH-26527 (Segfault when iterating a DatePeriod after a failed __unserialize())
--FILE--
<?php
$date = new DateTimeImmutable('2026-01-01 00:00:00 UTC');

$payloads = [
    'start only' => ['start' => $date],
    'start and current' => ['start' => $date, 'end' => null, 'current' => $date],
];

foreach ($payloads as $name => $payload) {
    echo "-- $name --\n";
    $period = (new ReflectionClass(DatePeriod::class))->newInstanceWithoutConstructor();

    try {
        $period->__unserialize($payload);
    } catch (Error $e) {
        echo $e::class, ': ', $e->getMessage(), "\n";
    }

    try {
        foreach ($period as $d) {
            echo "unreachable\n";
        }
    } catch (Error $e) {
        echo $e::class, ': ', $e->getMessage(), "\n";
    }

    unset($period);
}
?>
--EXPECT--
-- start only --
Error: Invalid serialization data for DatePeriod object
DateObjectError: Object of type DatePeriod has not been correctly initialized by calling parent::__construct() in its constructor
-- start and current --
Error: Invalid serialization data for DatePeriod object
DateObjectError: Object of type DatePeriod has not been correctly initialized by calling parent::__construct() in its constructor
