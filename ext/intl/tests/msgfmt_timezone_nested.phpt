--TEST--
MessageFormatter: nested date arguments use PHP's default time zone
--EXTENSIONS--
intl
--INI--
date.timezone=Asia/Tokyo
--ENV--
TZ=UTC
--FILE--
<?php
$d = new DateTimeImmutable('2023-03-27 10:00:00', new DateTimeZone('UTC'));

$args = ['d' => $d, 'n' => 1, 's' => 'x', 'c' => 0, 'o' => 1];
foreach ([
    'top level' => '{d, date,HH:mm}',
    'plural' => '{n, plural, other{{d, date,HH:mm}}}',
    'select' => '{s, select, other{{d, date,HH:mm}}}',
    'choice' => '{c, choice, 0#{d, date,HH:mm}}',
    'selectordinal' => '{o, selectordinal, other{{d, date,HH:mm}}}',
] as $name => $pattern) {
    echo $name, ': ', MessageFormatter::formatMessage('en', $pattern, $args), "\n";
}
?>
--EXPECT--
top level: 19:00
plural: 19:00
select: 19:00
choice: 19:00
selectordinal: 19:00
