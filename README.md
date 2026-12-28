# Shell Folder View Manager

Register folders to become applications!

You can turn any Windows Explorer folder into hosting an app using IShellView:

![image](docs/demo.png)


This also contains a sample on how to make a DirectUI Control Panel view in Explorer through a COM server with similar tricks:

![image](docs/cpldemo.png)

This one hosts an index.hmtl inside an IWebBrowser2 ActiveX control in a HWND hosted on top of DirectUI::HWNDHost component and Windows Explorer loads the UIFILE defining ths stuff from the COM Server's DLL resources.
IWebBrowser can be inspected with F12/F12Chooser.exe. lol.