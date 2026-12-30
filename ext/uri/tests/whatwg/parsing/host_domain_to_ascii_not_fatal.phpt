--TEST--
Test Uri\WhatWg\Url parsing - host - DomainToAscii is only a failure when the URL is rejected
--FILE--
<?php

function dump_errors(array $errors): void {
    foreach ($errors as $error) {
        echo "  ", $error->type->name, " ", var_export($error->failure, true), "\n";
    }
}

foreach (["https://_dmarc.example.com/", "https://a..b/", "https://ex<ample.com/", "https://a_b.com:99999/"] as $input) {
    $url = Uri\WhatWg\Url::parse($input, null, $errors);
    echo $input, ": ", $url?->toAsciiString() ?? "null", "\n";
    dump_errors($errors);
}

try {
    new Uri\WhatWg\Url("https://a_b.com:99999/");
} catch (Uri\WhatWg\InvalidUrlException $e) {
    echo $e->getMessage(), "\n";
}

try {
    (new Uri\WhatWg\Url("https://example.com/"))->withHost("a_b.0x999999999999");
} catch (Uri\WhatWg\InvalidUrlException $e) {
    echo $e->getMessage(), "\n";
    dump_errors($e->errors);
}

?>
--EXPECT--
https://_dmarc.example.com/: https://_dmarc.example.com/
  DomainToAscii false
https://a..b/: https://a..b/
  DomainToAscii false
https://ex<ample.com/: null
  DomainToAscii true
https://a_b.com:99999/: null
  DomainToAscii false
  PortOutOfRange true
The specified URI is malformed (PortOutOfRange)
The specified host is malformed (Ipv4NonNumericPart)
  DomainToAscii false
  Ipv4NonNumericPart true
