class FCR_Migration_0001
{
	static bool Apply(FCR_Batch batch)
	{
		// Baseline changes only the envelope. Keep the original payload intact.
		return batch.Validate();
	}
}
