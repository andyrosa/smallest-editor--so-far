using System.Text;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Windows.Storage.Pickers;

namespace WinUIEditor;

public sealed partial class EditorApplication : Application
{
    private Window? window;

    internal EditorApplication()
    {
        InitializeComponent();
    }

    protected override void OnLaunched(LaunchActivatedEventArgs arguments)
    {
        window = new EditorWindow();
        window.Activate();
    }
}

internal sealed class EditorWindow : Window
{
    private const int MaximumFileBytes = 1024 * 1024;
    private const string EditorTitle = "WinUI Editor";
    private readonly TextBox editor = new()
    {
        AcceptsReturn = true,
        TextWrapping = TextWrapping.Wrap,
        VerticalContentAlignment = VerticalAlignment.Top,
        IsSpellCheckEnabled = false,
        IsTextPredictionEnabled = false,
        FontFamily = new Microsoft.UI.Xaml.Media.FontFamily("Consolas")
    };
    private readonly StackPanel commands = new() { Orientation = Orientation.Horizontal };
    private string? filePath;
    private string savedText = "";
    private string lineEnding = "\r\n";
    private Encoding fileEncoding = new UTF8Encoding(false, true);
    private byte[] preamble = [];
    private bool closingConfirmed;
    private bool busy;

    internal EditorWindow()
    {
        Title = EditorTitle;
        Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
        ScrollViewer.SetVerticalScrollBarVisibility(editor, ScrollBarVisibility.Auto);
        var open = new Button { Content = "Open" };
        var save = new Button { Content = "Save" };
        open.Click += async (_, _) => await RunOperation(OpenFile);
        save.Click += async (_, _) => await RunOperation(async () => { await SaveFile(); });
        commands.Children.Add(open);
        commands.Children.Add(save);
        var layout = new Grid();
        layout.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
        layout.RowDefinitions.Add(new RowDefinition());
        Grid.SetRow(editor, 1);
        layout.Children.Add(commands);
        layout.Children.Add(editor);
        Content = layout;
        editor.TextChanged += (_, _) => Title =
            (editor.Text == savedText ? "" : "* ") + (filePath ?? EditorTitle);
        editor.Loaded += (_, _) => editor.Focus(FocusState.Programmatic);
        AppWindow.Closing += async (_, arguments) =>
        {
            if (closingConfirmed) return;
            arguments.Cancel = true;
            await RunOperation(async () =>
            {
                if (await ConfirmDiscard())
                {
                    closingConfirmed = true;
                    Close();
                }
            });
        };
    }

    private async Task RunOperation(Func<Task> operation)
    {
        if (busy) return;
        busy = true;
        foreach (var command in commands.Children.OfType<Button>()) command.IsEnabled = false;
        editor.IsReadOnly = true;
        try { await operation(); }
        catch (Exception exception)
        {
            await new ContentDialog
            {
                XamlRoot = editor.XamlRoot,
                Title = "File operation failed",
                Content = exception.Message,
                CloseButtonText = "Keep editing"
            }.ShowAsync();
        }
        finally
        {
            busy = false;
            foreach (var command in commands.Children.OfType<Button>()) command.IsEnabled = true;
            editor.IsReadOnly = false;
            editor.Focus(FocusState.Programmatic);
        }
    }

    private async Task<bool> ConfirmDiscard()
    {
        if (editor.Text == savedText) return true;
        var answer = await new ContentDialog
        {
            XamlRoot = editor.XamlRoot,
            Title = "Save changes?",
            Content = filePath ?? "Untitled file",
            PrimaryButtonText = "Save",
            SecondaryButtonText = "Discard",
            CloseButtonText = "Cancel",
            DefaultButton = ContentDialogButton.Primary
        }.ShowAsync();
        return answer == ContentDialogResult.Secondary ||
            (answer == ContentDialogResult.Primary && await SaveFile());
    }

    private async Task OpenFile()
    {
        if (!await ConfirmDiscard()) return;
        var picker = new FileOpenPicker();
        picker.FileTypeFilter.Add("*");
        WinRT.Interop.InitializeWithWindow.Initialize(picker,
            WinRT.Interop.WindowNative.GetWindowHandle(this));
        var selectedFile = await picker.PickSingleFileAsync();
        if (selectedFile is null) return;
        using var stream = File.OpenRead(selectedFile.Path);
        if (stream.Length > MaximumFileBytes)
            throw new IOException("The file exceeds the 1 MiB limit.");
        var bytes = new byte[checked((int)stream.Length)];
        stream.ReadExactly(bytes);
        var encoding = DetectEncoding(bytes);
        var marker = encoding.GetPreamble();
        var markerLength = bytes.AsSpan().StartsWith(marker) ? marker.Length : 0;
        var text = encoding.GetString(bytes, markerLength, bytes.Length - markerLength);
        var lineBreak = text.IndexOfAny(['\r', '\n']);
        lineEnding = lineBreak < 0 ? "\r\n" :
            text[lineBreak] == '\n' ? "\n" :
            lineBreak + 1 < text.Length && text[lineBreak + 1] == '\n' ? "\r\n" : "\r";
        editor.Text = text;
        filePath = selectedFile.Path;
        fileEncoding = encoding;
        preamble = bytes[..markerLength];
        savedText = editor.Text;
        Title = filePath;
        editor.Select(0, 0);
    }

    private static Encoding DetectEncoding(byte[] bytes)
    {
        Encoding[] encodings =
        [
            new UTF32Encoding(false, true, true), new UTF32Encoding(true, true, true),
            new UnicodeEncoding(false, true, true), new UnicodeEncoding(true, true, true),
            new UTF8Encoding(true, true)
        ];
        foreach (var encoding in encodings)
            if (bytes.AsSpan().StartsWith(encoding.GetPreamble())) return encoding;
        var utf8 = new UTF8Encoding(false, true);
        try { utf8.GetCharCount(bytes); return utf8; }
        catch (DecoderFallbackException)
        {
            return Encoding.GetEncoding(System.Globalization.CultureInfo.CurrentCulture.TextInfo.ANSICodePage,
                EncoderFallback.ExceptionFallback, DecoderFallback.ExceptionFallback);
        }
    }

    private async Task<bool> SaveFile()
    {
        var path = filePath;
        if (path is not null && editor.Text == savedText) return true;
        if (path is null)
        {
            var picker = new FileSavePicker { SuggestedFileName = "Untitled" };
            picker.FileTypeChoices.Add("Text", new List<string> { ".txt" });
            WinRT.Interop.InitializeWithWindow.Initialize(picker,
                WinRT.Interop.WindowNative.GetWindowHandle(this));
            var selectedFile = await picker.PickSaveFileAsync();
            if (selectedFile is null) return false;
            path = selectedFile.Path;
        }
        var bytes = fileEncoding.GetBytes(editor.Text.ReplaceLineEndings(lineEnding));
        var output = new byte[preamble.Length + bytes.Length];
        preamble.CopyTo(output, 0);
        bytes.CopyTo(output, preamble.Length);
        await File.WriteAllBytesAsync(path, output);
        filePath = path;
        savedText = editor.Text;
        Title = filePath;
        return true;
    }
}
