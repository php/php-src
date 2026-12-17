--TEST--
GHSA-m3cq-rxj5-32q9: self-referential global schema attribute is rejected
--EXTENSIONS--
soap
--FILE--
<?php
foreach (['inline', 'unprefixed', 'wsdl-import-wsdl', 'wsdl-import-xsd', 'xsd-import', 'xsd-include', 'xsd-redefine'] as $fixture) {
    try {
        new SoapClient(__DIR__ . "/GHSA-m3cq-rxj5-32q9/$fixture.wsdl", ['cache_wsdl' => WSDL_CACHE_NONE]);
    } catch (SoapFault $e) {
        echo "$fixture: {$e->getMessage()}\n";
    }
}
?>
--EXPECT--
inline: SoapClient::__construct(): Parsing Schema: recursive attribute 'ref' attribute 'urn:cycle:A'
unprefixed: SoapClient::__construct(): Parsing Schema: recursive attribute 'ref' attribute ':A'
wsdl-import-wsdl: SoapClient::__construct(): Parsing Schema: recursive attribute 'ref' attribute 'urn:cycle:A'
wsdl-import-xsd: SoapClient::__construct(): Parsing Schema: recursive attribute 'ref' attribute 'urn:cycle:A'
xsd-import: SoapClient::__construct(): Parsing Schema: recursive attribute 'ref' attribute 'urn:cycle:A'
xsd-include: SoapClient::__construct(): Parsing Schema: recursive attribute 'ref' attribute 'urn:cycle:A'
xsd-redefine: SoapClient::__construct(): Parsing Schema: recursive attribute 'ref' attribute 'urn:cycle:A'
