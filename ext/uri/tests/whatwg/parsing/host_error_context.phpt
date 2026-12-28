--TEST--
Uri\WhatWg\Url IPv4 and domain validation error contexts point into the input
--FILE--
<?php

foreach (["http://0x7f.1/", "http://0X7F.1:80/path", "https://1.2.3.4./x", "http://a%3Cb.com/", "http://EX<ample/"] as $input) {
    Uri\WhatWg\Url::parse($input, null, $errors);

    foreach ($errors as $error) {
        echo $input, ": ", $error->type->name, " ", var_export($error->context, true), "\n";
    }
}

?>
--EXPECT--
http://0x7f.1/: Ipv4NonDecimalPart '0x7f.1/'
http://0X7F.1:80/path: Ipv4NonDecimalPart '0X7F.1:80/path'
https://1.2.3.4./x: DomainToAscii '1.2.3.4./x'
https://1.2.3.4./x: Ipv4EmptyPart '/x'
http://a%3Cb.com/: DomainToAscii 'a%3Cb.com/'
http://EX<ample/: DomainToAscii 'EX<ample/'
