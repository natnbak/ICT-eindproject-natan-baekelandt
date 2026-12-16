using System.IO;
using System.IO.Ports;
using System.Text;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Data;
using System.Windows.Documents;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Navigation;
using System.Windows.Shapes;

namespace ICT_eindproject_WPF_applicatie
{
    /// <summary>
    /// Interaction logic for MainWindow.xaml
    /// </summary>
    public partial class MainWindow : Window
    {
        private const int BaudRate = 9600;
        private const string CommandTest = "TEST";
        private const string CommandCheck = "CHECK";
        private const string CommandReset = "RESET";
        private const string ResultsRelativeFileName = "reactietijden_log.csv";

        private readonly SerialPort _serialPort = new SerialPort();
        private readonly List<ReactionMeasurement> _measurements = new List<ReactionMeasurement>();
        private readonly Ellipse[] _startLights;
        private int _attemptCounter = 0;

        public MainWindow()
        {
            InitializeComponent();

            _startLights = new[] { Light1, Light2, Light3, Light4, Light5 };

            _serialPort.BaudRate = BaudRate;
            _serialPort.Parity = Parity.None;
            _serialPort.DataBits = 8;
            _serialPort.StopBits = StopBits.One;
            _serialPort.NewLine = "\n";
            _serialPort.DataReceived += SerialPort_DataReceived;

            RefreshComPorts();
            UpdateControlStates(isConnected: false);
        }

        private void RefreshComPorts()
        {
            string[] ports = SerialPort.GetPortNames();
            ComPortComboBox.ItemsSource = ports;

            if (ports.Length > 0 && ComPortComboBox.SelectedItem == null)
            {
                ComPortComboBox.SelectedIndex = 0;
            }
        }

        private void RefreshPortsButton_Click(object sender, RoutedEventArgs e)
        {
            RefreshComPorts();
            AppendLog("COM-poorten vernieuwd.");
        }

        private void ConnectButton_Click(object sender, RoutedEventArgs e)
        {
            if (ComPortComboBox.SelectedItem == null)
            {
                AppendLog("Geen COM-poort geselecteerd.");
                return;
            }
            //deze string is aangepast door AI
            string? selectedPort = ComPortComboBox.SelectedItem as string;
            if (string.IsNullOrWhiteSpace(selectedPort))
            {
                AppendLog("Geen geldige COM-poort geselecteerd.");
                return;
            }

            try
            {
                if (_serialPort.IsOpen)
                {
                    _serialPort.Close();
                }

                _serialPort.PortName = selectedPort;
                _serialPort.Open();

                UpdateControlStates(isConnected: true);
                ConnectionStatusText.Text = $"Status: Verbonden ({selectedPort})";
                LiveStateText.Text = "Toestand: Verbonden";
                AppendLog($"Verbonden met {selectedPort} op {BaudRate} baud.");
            }
            catch (Exception ex)
            {
                UpdateControlStates(isConnected: false);
                ConnectionStatusText.Text = "Status: Verbindingsfout";
                AppendLog($"Kon niet verbinden: {ex.Message}");
            }
        }

        private void DisconnectButton_Click(object sender, RoutedEventArgs e)
        {
            CloseSerialConnection();
            UpdateControlStates(isConnected: false);
            ConnectionStatusText.Text = "Status: Niet verbonden";
            LiveStateText.Text = "Toestand: Niet verbonden";
            ResetLightsVisual();
            AppendLog("Verbinding verbroken.");
        }

        private void StartTestButton_Click(object sender, RoutedEventArgs e)
        {
            SendSerialCommand(CommandTest);
        }

        private void CheckLedsButton_Click(object sender, RoutedEventArgs e)
        {
            SendSerialCommand(CommandCheck);
        }

        private void ResetButton_Click(object sender, RoutedEventArgs e)
        {
            SendSerialCommand(CommandReset);
            ResetLightsVisual();
        }

        private void SendSerialCommand(string command)
        {
            if (!_serialPort.IsOpen)
            {
                AppendLog("Kan commando niet verzenden: poort is niet open.");
                return;
            }

            try
            {
                _serialPort.WriteLine(command);
                AppendLog($"Verzonden: {command}");
            }
            catch (Exception ex)
            {
                AppendLog($"Fout bij verzenden ({command}): {ex.Message}");
            }
        }

        private void SerialPort_DataReceived(object sender, SerialDataReceivedEventArgs e)
        {
            try
            {
                string line = _serialPort.ReadLine().Trim();
                if (!string.IsNullOrEmpty(line))
                {
                    Dispatcher.Invoke(() => ProcessIncomingMessage(line));
                }
            }
            catch (Exception ex)
            {
                Dispatcher.Invoke(() => AppendLog($"Leesfout op seriële poort: {ex.Message}"));
            }
        }

        private void ProcessIncomingMessage(string message)
        {
            AppendLog($"Ontvangen: {message}");

            if (message == "READY")
            {
                LiveStateText.Text = "Toestand: Klaar voor meting";
                ResetLightsVisual();
            }
            else if (message == "ARMED")
            {
                LiveStateText.Text = "Toestand: Startsequentie gestart...";
                ResetLightsVisual();
            }
            else if (message.StartsWith("LIGHT:"))
            {
                string part = message.Substring("LIGHT:".Length);
                if (int.TryParse(part, out int lightNumber) && lightNumber >= 1 && lightNumber <= _startLights.Length)
                {
                    _startLights[lightNumber - 1].Fill = Brushes.Red;
                    LiveStateText.Text = $"Toestand: Startlicht {lightNumber} aan";
                }
            }
            else if (message == "OUT")
            {
                foreach (Ellipse light in _startLights)
                {
                    light.Fill = Brushes.LimeGreen;
                }
                LiveStateText.Text = "Toestand: LICHTEN UIT - Druk nu op de knop!";
            }
            else if (message == "FALSE_START")
            {
                _attemptCounter++;
                var measurement = new ReactionMeasurement(_attemptCounter, null, "VALSE START", true);
                RecordMeasurement(measurement);
                LiveStateText.Text = "Toestand: Valse start!";
                ResetLightsVisual();
            }
            else if (message.StartsWith("RESULT:"))
            {
                string[] parts = message.Split(':');
                if (parts.Length >= 3 && int.TryParse(parts[1], out int reactionMs))
                {
                    _attemptCounter++;
                    string category = parts[2];
                    var measurement = new ReactionMeasurement(_attemptCounter, reactionMs, category, false);
                    RecordMeasurement(measurement);
                    LiveStateText.Text = $"Toestand: {reactionMs} ms ({category})";
                }
            }
            else if (message == "CHECK_WAIT")
            {
                foreach (Ellipse light in _startLights)
                {
                    light.Fill = Brushes.Gold;
                }
                LiveStateText.Text = "Toestand: Alle LED's aan - Druk op knop voor CHECK_OK";
            }
            else if (message == "CHECK_OK")
            {
                ResetLightsVisual();
                LiveStateText.Text = "Toestand: Hardware check OK";
            }
            else if (message == "ABORTED")
            {
                ResetLightsVisual();
                LiveStateText.Text = "Toestand: Meting afgebroken";
            }
        }

        private void RecordMeasurement(ReactionMeasurement measurement)
        {
            _measurements.Add(measurement);
            ResultsListBox.Items.Add(measurement.SummaryText);
            UpdateStatistics();
        }

        private void UpdateStatistics()
        { //deze list is aangepast door AI
            List<int> validTimes = _measurements
    .Where(m => !m.IsFalseStart && m.ReactionTimeMs.HasValue)
    .Select(m => m.ReactionTimeMs!.Value)
    .ToList();

            if (validTimes.Count == 0)
            {
                StatsText.Text = "Laatste tijd: - ms | Gemiddelde: - ms | Beste: - ms";
                return;
            }

            int latest = validTimes.Last();
            double average = validTimes.Average();
            int best = validTimes.Min();

            StatsText.Text = $"Laatste tijd: {latest} ms | Gemiddelde: {average:F1} ms | Beste: {best} ms";
        }

        private void SaveCsvButton_Click(object sender, RoutedEventArgs e)
        {
            try
            {  //deze string is aangepast door AI
                string fullPath = System.IO.Path.Combine(AppDomain.CurrentDomain.BaseDirectory, ResultsRelativeFileName);
                bool writeHeader = !File.Exists(fullPath);

                using (var writer = new StreamWriter(fullPath, append: true))
                {
                    if (writeHeader)
                    {
                        writer.WriteLine("Poging;Tijdstip;Reactietijd_ms;Categorie;ValseStart");
                    }

                    foreach (ReactionMeasurement item in _measurements)
                    {
                        writer.WriteLine(item.ToCsvLine());
                    }
                }

                AppendLog($"Resultaten opgeslagen naar {ResultsRelativeFileName}.");
            }
            catch (Exception ex)
            {
                AppendLog($"Fout bij opslaan van CSV: {ex.Message}");
            }
        }

        private void ResetLightsVisual()
        {
            foreach (Ellipse light in _startLights)
            {
                light.Fill = new SolidColorBrush(Color.FromRgb(0x44, 0x44, 0x44));
            }
        }

        private void UpdateControlStates(bool isConnected)
        {
            ConnectButton.IsEnabled = !isConnected;
            DisconnectButton.IsEnabled = isConnected;
            StartTestButton.IsEnabled = isConnected;
            CheckLedsButton.IsEnabled = isConnected;
            ResetButton.IsEnabled = isConnected;
            ComPortComboBox.IsEnabled = !isConnected;
        }

        private void AppendLog(string text)
        {
            SerialLogTextBox.AppendText($"[{DateTime.Now:HH:mm:ss}] {text}{Environment.NewLine}");
            SerialLogTextBox.ScrollToEnd();
        }

        private void CloseSerialConnection()
        {
            try
            {
                if (_serialPort.IsOpen)
                {
                    _serialPort.Close();
                }
            }
            catch
            {
                // Voorkom crash bij sluiten van venster
            }
        }

        private void Window_Closing(object sender, System.ComponentModel.CancelEventArgs e)
        {
            _serialPort.DataReceived -= SerialPort_DataReceived;
            CloseSerialConnection();
        }
    }
}