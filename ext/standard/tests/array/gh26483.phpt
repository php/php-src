--TEST--
GH-26483 (Array functions continue comparing after a comparison has thrown)
--FILE--
<?php

function zones(int $n): array {
    return array_map(fn() => new DateTimeZone('Europe/Berlin'), range(1, $n));
}

/* Objects of different kinds are next to each other in any comparison order. */
function mixed_zones(int $n): array {
    $array = [];
    for ($i = 0; $i < $n; $i++) {
        $array[] = new DateTimeZone($i % 2 ? '+01:00' : 'Europe/Berlin');
    }
    return $array;
}

function test(string $name, Closure $function): void {
    try {
        $function();
        echo "$name: no exception\n";
    } catch (DateException $e) {
        echo $name, ": ", $e->getMessage(), $e->getPrevious() ? " (chained)" : "", "\n";
    }
}

$offset = new DateTimeZone('+01:00');

test('in_array', fn() => in_array($offset, zones(3)));
test('array_search', fn() => array_search($offset, zones(3)));
test('array_keys', fn() => array_keys(zones(3), $offset));
test('min with array', fn() => min(mixed_zones(4)));
test('max with array', fn() => max(mixed_zones(4)));
test('min with arguments', fn() => min($offset, ...zones(3)));
test('max with arguments', fn() => max(...mixed_zones(4)));
test('array_unique', fn() => array_unique(mixed_zones(4), SORT_REGULAR));

foreach (['sort', 'rsort', 'asort', 'arsort', 'array_multisort'] as $function) {
    /* Insertion sort is used for up to 16 elements. */
    foreach ([4, 40] as $n) {
        test("$function with $n elements", function () use ($function, $n) {
            $array = mixed_zones($n);
            $function($array);
        });
    }
}

test('ArrayObject::asort', fn() => (new ArrayObject(mixed_zones(4)))->asort());
test('ArrayObject::uasort', fn() => (new ArrayObject(mixed_zones(4)))->uasort(fn($a, $b) => $a <=> $b));

?>
--EXPECT--
in_array: Cannot compare two different kinds of DateTimeZone objects
array_search: Cannot compare two different kinds of DateTimeZone objects
array_keys: Cannot compare two different kinds of DateTimeZone objects
min with array: Cannot compare two different kinds of DateTimeZone objects
max with array: Cannot compare two different kinds of DateTimeZone objects
min with arguments: Cannot compare two different kinds of DateTimeZone objects
max with arguments: Cannot compare two different kinds of DateTimeZone objects
array_unique: Cannot compare two different kinds of DateTimeZone objects
sort with 4 elements: Cannot compare two different kinds of DateTimeZone objects
sort with 40 elements: Cannot compare two different kinds of DateTimeZone objects
rsort with 4 elements: Cannot compare two different kinds of DateTimeZone objects
rsort with 40 elements: Cannot compare two different kinds of DateTimeZone objects
asort with 4 elements: Cannot compare two different kinds of DateTimeZone objects
asort with 40 elements: Cannot compare two different kinds of DateTimeZone objects
arsort with 4 elements: Cannot compare two different kinds of DateTimeZone objects
arsort with 40 elements: Cannot compare two different kinds of DateTimeZone objects
array_multisort with 4 elements: Cannot compare two different kinds of DateTimeZone objects
array_multisort with 40 elements: Cannot compare two different kinds of DateTimeZone objects
ArrayObject::asort: Cannot compare two different kinds of DateTimeZone objects
ArrayObject::uasort: Cannot compare two different kinds of DateTimeZone objects
