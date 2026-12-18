@{
    Product = @(
        @{ Source = 'src\Helpers.cpp'; Options = '/EHa'; ForcedInclude = 'HelpersFaults.h' }
        @{ Source = 'src\PathLib.cpp'; Options = '/EHa' }
    )
    Libraries = 'shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib'
    # Debug builds DbgLog and the assertions of the inline helpers.
    Configurations = @('Release', 'Debug')
}
