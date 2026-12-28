DefinitionBlock ("", "SSDT", 2, "VITALS", "TESTBATT", 1)
{
    Scope (\_SB)
    {
        Device (BAT0)
        {
            Name (_HID, EisaId ("PNP0C0A"))
            Name (_UID, Zero)
            Name (_STA, 0x1F)
            Name (_BIF, Package () {
                0, 50000, 50000, 1, 11000, 5000, 2000, 1, 1,
                "Guest", "0000", "LION", "Vitals"
            })
            Name (_BST, Package () {1, 5000, 31000, 11000})
        }
    }
}
