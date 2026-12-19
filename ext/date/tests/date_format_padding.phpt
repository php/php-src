--TEST--
date_format() and DateInterval::format(): zero padding and signs of numbers and offsets
--FILE--
<?php
$utc = new DateTimeZone('UTC');
$d = (new DateTimeImmutable('2000-01-01 05:06:07.000089', $utc))->setDate(-5, 3, 4);
echo $d->format('c|Y|x|X|y|r|u|v|W|U'), "\n";
foreach ([-10000, 5, 9999, 10000] as $year) {
    echo $d->setDate($year, 1, 1)->format('Y|x|X|c'), "\n";
}
foreach (['-03:30', '+05:45:30'] as $zone) {
    echo (new DateTimeImmutable('0005-01-02 03:04:05', new DateTimeZone($zone)))->format('c|r|O|P|p|e'), "\n";
}
$iv = new DateInterval('P1D');
$iv->y = -5;
$iv->d = -3;
$iv->s = -7;
$iv->f = -0.000042;
echo $iv->format('%Y|%y|%D|%d|%S|%s|%F|%f|%R|%r'), "\n";
$iv->invert = 1;
echo $iv->format('%R|%r|%a'), "\n";
--EXPECT--
-005-03-04T05:06:07+00:00|-0005|-0005|-0005|-5|Sat, 04 Mar -005 05:06:07 +0000|000089|000|09|-62319610433
-10000|-10000|-10000|-10000-01-01T05:06:07+00:00
0005|0005|+0005|0005-01-01T05:06:07+00:00
9999|9999|+9999|9999-01-01T05:06:07+00:00
10000|+10000|+10000|10000-01-01T05:06:07+00:00
0005-01-02T03:04:05-03:30|Sun, 02 Jan 0005 03:04:05 -0330|-0330|-03:30|-03:30|-03:30
0005-01-02T03:04:05+05:45|Sun, 02 Jan 0005 03:04:05 +0545|+0545|+05:45|+05:45|+05:45:30
-5|-5|-3|-3|-7|-7|-00042|-42|+|
-|-|(unknown)
