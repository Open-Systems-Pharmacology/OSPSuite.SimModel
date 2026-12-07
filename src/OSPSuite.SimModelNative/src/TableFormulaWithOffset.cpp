#include "SimModel/TableFormulaWithOffset.h"
#include "SimModel/Simulation.h"
#include "XMLWrapper/XMLHelper.h"
#include "SimModel/ConstantFormula.h"
#include "SimModel/Parameter.h"
#include "SimModel/MathHelper.h"

namespace SimModelNative
{
   using namespace std;

   TableFormulaWithOffset::TableFormulaWithOffset(void)
   {
      _tableObjectId = INVALID_QUANTITY_ID;
      _offsetObjectId = INVALID_QUANTITY_ID;
      _tableObject = NULL;
      _offsetObject = NULL;
      _tableFormula = NULL;
   }

   TableFormulaWithOffset::~TableFormulaWithOffset(void)
   {}

   void TableFormulaWithOffset::LoadFromXMLNode(const XMLNode& pNode)
   {
      // Check if the current tag is actually the one we expect
      assert(pNode.HasName(XMLConstants::TableWithOffsetFormula));

      //common object base part
      ObjectBase::LoadFromXMLNode(pNode);

      XMLNode pTableNode = pNode.GetChildNode(XMLConstants::TableObject);
      _tableObjectId = (long)pTableNode.GetAttribute(XMLConstants::Id, INVALID_QUANTITY_ID);

      XMLNode pOffsetNode = pNode.GetChildNode(XMLConstants::OffsetObject);
      _offsetObjectId = (long)pOffsetNode.GetAttribute(XMLConstants::Id, INVALID_QUANTITY_ID);
   }

   void TableFormulaWithOffset::XMLFinalizeInstance(const XMLNode& pNode, Simulation* sim)
   {
      const char* ERROR_SOURCE = "TableFormulaWithOffset::XMLFinalizeInstance";

      ObjectBase::XMLFinalizeInstance(pNode, sim);

      _tableObject = sim->AllQuantities().GetObjectById(_tableObjectId);
      if (_tableObject == NULL)
         throw ErrorData(ErrorData::ED_ERROR, ERROR_SOURCE, "TableWithOffset-Formula with id=" + _idAsString + " references invalid table object with id " + XMLHelper::ToString(_tableObjectId));

      long tableFormulaId = _tableObject->GetFormulaId();

      if (tableFormulaId != INVALID_QUANTITY_ID)
      {
         Formula* formula = sim->Formulas().GetObjectById(tableFormulaId);

         if (formula == NULL)
            throw ErrorData(ErrorData::ED_ERROR, ERROR_SOURCE, "Object with id " + XMLHelper::ToString(_tableObjectId) + " references invalid formula");

         _tableFormula = dynamic_cast<TableFormula*>(formula);
         if (_tableFormula == NULL)
            throw ErrorData(ErrorData::ED_ERROR, ERROR_SOURCE, "TableWithOffset-Formula with id=" + _idAsString + " references nontable object with id " + XMLHelper::ToString(_tableObjectId));
      }

      _offsetObject = sim->AllQuantities().GetObjectById(_offsetObjectId);
      if (_offsetObject == NULL)
         throw ErrorData(ErrorData::ED_ERROR, ERROR_SOURCE, "TableWithOffset-Formula with id=" + _idAsString + " references invalid offset object with id " + XMLHelper::ToString(_offsetObjectId));
   }

   bool TableFormulaWithOffset::Simplify(bool forCurrentRunOnly)
   {
      assert((_tableObject != NULL) && (_offsetObject != NULL));

      return (_tableObject->Simplify(forCurrentRunOnly) && _offsetObject->Simplify(forCurrentRunOnly));
   }

   string TableFormulaWithOffset::Equation()
   {
      return "Table(X-Offset)";
   }

   double TableFormulaWithOffset::DE_Compute(const double* y, const double time, ScaleFactorUsageMode scaleFactorMode)
   {
      assert((_tableObject != NULL) && (_offsetObject != NULL));

      double offset = _offsetObject->GetValue(y, time, scaleFactorMode);

      return _tableObject->GetValue(y, time - offset, scaleFactorMode);
   }

   void TableFormulaWithOffset::DE_Jacobian(double** jacobian, const double* y, const double time, const int iEquation, const double preFactor)
   {
      assert((_tableObject != NULL) && (_offsetObject != NULL));

      if (preFactor == 0.0)
         return;

      double offset = _offsetObject->GetValue(y, time, USE_SCALEFACTOR);

      _tableObject->DE_Jacobian(jacobian, y, time - offset, iEquation, preFactor);

      const bool forCurrentRunOnly = true;
      if (_offsetObject->IsConstant(forCurrentRunOnly))
         return;

      //TODO offsets which are not parameters are not taken into account (s. HasCompleteJacobian)
      if (dynamic_cast<Parameter*>(_offsetObject) == NULL)
         return;

      TableFormula* tableFormula = dynamic_cast<TableFormula*>(_tableObject->GetFormula());
      if (tableFormula == NULL)
         return; //table object is constant

      //Formula:    (R)  = Table(time - Offset)
      //Derivative: (R)' = -Table'(time - Offset) * (Offset)'
      _offsetObject->DE_Jacobian(jacobian, y, time, iEquation, -preFactor * tableFormula->GetDerivative(time - offset));
   }

   bool TableFormulaWithOffset::HasCompleteJacobian()
   {
      const bool forCurrentRunOnly = true;
      return _offsetObject->IsConstant(forCurrentRunOnly) || dynamic_cast<Parameter*>(_offsetObject) != NULL;
   }

   Formula* TableFormulaWithOffset::DE_Jacobian(const int iEquation)
   {
      return _tableObject->DE_Jacobian(iEquation); // TODO: fix
   }

   Formula* TableFormulaWithOffset::clone()
   {
      return new ConstantFormula(0.0);
      TableFormulaWithOffset* f = new TableFormulaWithOffset();

      // TODO: fix

      return f;
   }

   Formula* TableFormulaWithOffset::RecursiveSimplify()
   {
      return this;
   }

   void TableFormulaWithOffset::SetQuantityReference(const QuantityReference& quantityReference)
   {
      assert((_tableObject != NULL) && (_offsetObject != NULL));
   }

   bool TableFormulaWithOffset::IsZero(void)
   {
      assert((_tableObject != NULL) && (_offsetObject != NULL));

      const bool forCurrentRunOnly = false;
      return (_tableObject->IsConstant(forCurrentRunOnly) &&
         (_tableObject->GetValue(NULL, 0.0, USE_SCALEFACTOR) == 0));
   }

   bool TableFormulaWithOffset::IsRefIndependent(double& value)
   {
      return false;
   }

   vector < HierarchicalFormulaObject* > TableFormulaWithOffset::GetUsedHierarchicalFormulaObjects()
   {
      assert((_tableObject != NULL) && (_offsetObject != NULL));

      vector<HierarchicalFormulaObject* > hfos;

      hfos.push_back((HierarchicalFormulaObject*)_tableObject);
      hfos.push_back((HierarchicalFormulaObject*)_offsetObject);

      return hfos;
   }

   void TableFormulaWithOffset::Finalize()
   {
      assert((_tableObject != NULL) && (_offsetObject != NULL));
   }

   vector <double> TableFormulaWithOffset::RestartTimePoints()
   {
      //table formula can be NULL if the original table formula was constant and thus was replaced by its value
      if (_tableFormula == NULL)
         return vector<double>();

      double offset;

      const bool forCurrentRunOnly = false;
      if (_offsetObject->IsConstant(forCurrentRunOnly))
      {
         offset = _offsetObject->GetValue(NULL, 0.0, USE_SCALEFACTOR);
      }
      else
      {
         offset = 0.0;
      }

      vector <double> tableObjectRestartTimes = _tableFormula->RestartTimePoints();

      vector <double> restartTimes;

      for (size_t i = 0; i < tableObjectRestartTimes.size(); i++)
      {
         restartTimes.push_back(tableObjectRestartTimes[i] + offset);
      }

      return restartTimes;
   }

   void TableFormulaWithOffset::WriteFormulaMatlabCode(ostream& mrOut)
   {
      const char* ERROR_SOURCE = "TableFormulaWithOffset::WriteFormulaMatlabCode";

      assert((_tableObject != NULL) && (_offsetObject != NULL));

      Parameter* tableParameter = dynamic_cast<Parameter*>(_tableObject);

      if ((tableParameter == NULL) || !tableParameter->IsTable())
         throw ErrorData(ErrorData::ED_ERROR, ERROR_SOURCE, "Table formula with offset referencing a non-table parameter is not supported by matlab export" + FormulaInfoForErrorMessage());

      //the referenced table parameter is exported as a global function handle
      //(s. MatlabODEExporter::WriteTableParametersFile), so it can be evaluated
      //at the shifted time point
      mrOut << "EvalParameter(" << tableParameter->GetShortUniqueName() << ", Time - (";
      WriteOffsetMatlabCode(mrOut);
      mrOut << "), y)";
   }

   void TableFormulaWithOffset::WriteOffsetMatlabCode(ostream& mrOut)
   {
      const char* ERROR_SOURCE = "TableFormulaWithOffset::WriteOffsetMatlabCode";

      const bool forCurrentRunOnly = false;

      if (_offsetObject->IsConstant(forCurrentRunOnly))
      {
         mrOut << MathHelper::ToString(_offsetObject->GetValue(NULL, 0.0, USE_SCALEFACTOR));
         return;
      }

      Parameter* offsetParameter = dynamic_cast<Parameter*>(_offsetObject);

      if (offsetParameter == NULL)
         throw ErrorData(ErrorData::ED_ERROR, ERROR_SOURCE, "Table formula with a nonconstant, nonparameter offset is not supported by matlab export" + FormulaInfoForErrorMessage());

      if (offsetParameter->IsChangedBySwitch() || offsetParameter->IsTable())
         mrOut << "EvalParameter(" << offsetParameter->GetShortUniqueName() << ", Time, y)";
      else
         mrOut << offsetParameter->GetShortUniqueName();
   }

   void TableFormulaWithOffset::WriteFormulaCppCode(ostream& mrOut)
   {
      const char* ERROR_SOURCE = "TableFormulaWithOffset::WriteFormulaCppCode";

      throw ErrorData(ErrorData::ED_ERROR, ERROR_SOURCE, "Table formulas with offset not supported by C++ export" + FormulaInfoForErrorMessage());
   }

   void TableFormulaWithOffset::AppendUsedVariables(set<int>& usedVariablesIndices, const set<int>& variablesIndicesUsedInSwitchAssignments)
   {
      _tableObject->AppendUsedVariables(usedVariablesIndices, variablesIndicesUsedInSwitchAssignments);
      _offsetObject->AppendUsedVariables(usedVariablesIndices, variablesIndicesUsedInSwitchAssignments);
   }

   void TableFormulaWithOffset::AppendUsedParameters(std::set<int>& usedParameterIDs)
   {
      _tableObject->AppendUsedParameters(usedParameterIDs);
      _offsetObject->AppendUsedParameters(usedParameterIDs);
   }

   void TableFormulaWithOffset::UpdateIndicesOfReferencedVariables()
   {
      _tableObject->UpdateIndicesOfReferencedVariables();
      _offsetObject->UpdateIndicesOfReferencedVariables();
   }

}//.. end "namespace SimModelNative"