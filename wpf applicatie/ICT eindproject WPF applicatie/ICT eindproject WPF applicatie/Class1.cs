using System;
using System.Collections.Generic;
using System.Text;

namespace ICT_eindproject_WPF_applicatie
{
    /// <summary> 
    /// Zelfgeschreven modelklasse om één reactietijdmeting (of valse start) netjes bij te houden.
    /// </summary>
    /// Dit is gegenereerd door AI
    public class ReactionMeasurement
    {
        public int AttemptNumber { get; set; }
        public DateTime Timestamp { get; set; }
        public int? ReactionTimeMs { get; set; }
        public string Category { get; set; }
        public bool IsFalseStart { get; set; }

        public ReactionMeasurement(int attemptNumber, int? reactionTimeMs, string category, bool isFalseStart)
        {
            AttemptNumber = attemptNumber;
            Timestamp = DateTime.Now;
            ReactionTimeMs = reactionTimeMs;
            Category = string.IsNullOrWhiteSpace(category) ? "ONBEKEND" : category.Trim();
            IsFalseStart = isFalseStart;
        }

        public string SummaryText
        {
            get
            {
                if (IsFalseStart)
                {
                    return $"#{AttemptNumber} [{Timestamp:HH:mm:ss}] - VALSE START";
                }

                return $"#{AttemptNumber} [{Timestamp:HH:mm:ss}] - {ReactionTimeMs} ms ({Category})";
            }
        }

        public string ToCsvLine()
        {
            string timeValue = ReactionTimeMs.HasValue ? ReactionTimeMs.Value.ToString() : "";
            return $"{AttemptNumber};{Timestamp:yyyy-MM-dd HH:mm:ss};{timeValue};{Category};{IsFalseStart}";
        }
    }
}